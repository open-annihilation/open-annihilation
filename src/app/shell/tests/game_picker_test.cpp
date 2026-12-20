// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell opens the picker in the neutral tones and turns each kind of
// choice into the start that follows.
#include "oa/app/shell/game_picker.hpp"

#include "oa/formats/jpeg.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace picker = oa::ui::game_picker;
namespace kit = oa::ui::kit;

void opening_selects_the_neutral_set() {
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    const picker::Screen screen = oa::app::open_game_picker({});
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::neutral);
    OA_CHECK(screen.tone == kit::ToneSet::neutral);
    OA_CHECK(std::string_view(screen.id) == "oa_choose_game");
    OA_CHECK(screen.control_count == 4);
}

void each_kind_of_choice() {
    const oa::app::PickerLaunch play = oa::app::launch_for(picker::Action::play_kingdoms);
    OA_CHECK(play.kind == oa::app::PickerLaunch::Kind::play);
    OA_CHECK(play.game == oa::app::PickerGame::kingdoms);
    OA_CHECK(!play.demo);

    const oa::app::PickerLaunch demo = oa::app::launch_for(picker::Action::play_totala_demo);
    OA_CHECK(demo.kind == oa::app::PickerLaunch::Kind::play);
    OA_CHECK(demo.game == oa::app::PickerGame::totala);
    OA_CHECK(demo.demo);

    const oa::app::PickerLaunch files = oa::app::launch_for(picker::Action::locate_totala);
    OA_CHECK(files.kind == oa::app::PickerLaunch::Kind::game_files);
    OA_CHECK(files.game == oa::app::PickerGame::totala);
    OA_CHECK(!files.demo);

    const oa::app::PickerLaunch kingdoms_files =
        oa::app::launch_for(picker::Action::locate_kingdoms);
    OA_CHECK(kingdoms_files.kind == oa::app::PickerLaunch::Kind::game_files);
    OA_CHECK(kingdoms_files.game == oa::app::PickerGame::kingdoms);

    const oa::app::PickerLaunch installer = oa::app::launch_for(picker::Action::installer_kingdoms);
    OA_CHECK(installer.kind == oa::app::PickerLaunch::Kind::installer);
    OA_CHECK(installer.game == oa::app::PickerGame::kingdoms);
    OA_CHECK(!installer.demo);

    const oa::app::PickerLaunch totala = oa::app::launch_for(picker::Action::play_totala);
    OA_CHECK(totala.kind == oa::app::PickerLaunch::Kind::play);
    OA_CHECK(totala.game == oa::app::PickerGame::totala);
    OA_CHECK(!totala.demo);

    const oa::app::PickerLaunch kingdoms_demo =
        oa::app::launch_for(picker::Action::play_kingdoms_demo);
    OA_CHECK(kingdoms_demo.kind == oa::app::PickerLaunch::Kind::play);
    OA_CHECK(kingdoms_demo.game == oa::app::PickerGame::kingdoms);
    OA_CHECK(kingdoms_demo.demo);

    const oa::app::PickerLaunch totala_installer =
        oa::app::launch_for(picker::Action::installer_totala);
    OA_CHECK(totala_installer.kind == oa::app::PickerLaunch::Kind::installer);
    OA_CHECK(totala_installer.game == oa::app::PickerGame::totala);
    OA_CHECK(!totala_installer.demo);

    const oa::app::PickerLaunch cancel = oa::app::launch_for(picker::Action::cancel);
    OA_CHECK(cancel.kind == oa::app::PickerLaunch::Kind::cancel);

    const oa::app::PickerLaunch stay = oa::app::launch_for(picker::Action::none);
    OA_CHECK(stay.kind == oa::app::PickerLaunch::Kind::stay);
}

void the_choice_names_the_start() {
    const oa::app::PickerChoice kingdoms =
        oa::app::choice_from(oa::app::launch_for(picker::Action::play_kingdoms));
    OA_CHECK(!kingdoms.stays());
    OA_CHECK(!kingdoms.leaves());
    OA_CHECK(kingdoms.start.game == oa::app::GameId::kingdoms);
    OA_CHECK(!kingdoms.start.demo);
    OA_CHECK(!kingdoms.start.files);
    OA_CHECK(!kingdoms.start.installer);

    const oa::app::PickerChoice demo =
        oa::app::choice_from(oa::app::launch_for(picker::Action::play_totala_demo));
    OA_CHECK(demo.start.game == oa::app::GameId::totala);
    OA_CHECK(demo.start.demo);
    OA_CHECK(!demo.stays());

    const oa::app::PickerChoice files =
        oa::app::choice_from(oa::app::launch_for(picker::Action::locate_kingdoms));
    OA_CHECK(files.start.files);
    OA_CHECK(!files.start.installer);
    OA_CHECK(files.start.game == oa::app::GameId::kingdoms);

    const oa::app::PickerChoice installer =
        oa::app::choice_from(oa::app::launch_for(picker::Action::installer_totala));
    OA_CHECK(installer.start.installer);
    OA_CHECK(!installer.start.files);
    OA_CHECK(installer.start.game == oa::app::GameId::totala);
    OA_CHECK(!installer.start.demo);

    const oa::app::PickerChoice cancel =
        oa::app::choice_from(oa::app::launch_for(picker::Action::cancel));
    OA_CHECK(cancel.leaves());
    OA_CHECK(!cancel.stays());

    const oa::app::PickerChoice waiting =
        oa::app::choice_from(oa::app::launch_for(picker::Action::none));
    OA_CHECK(waiting.stays());
    OA_CHECK(!waiting.leaves());
}

void the_choice_is_copied() {
    oa::app::GameId game = oa::app::GameId::totala;
    bool demo = false;
    bool files = false;
    bool installer = false;
    oa::app::ChosenStart chosen;
    chosen.game = oa::app::GameId::kingdoms;
    chosen.demo = true;
    chosen.files = true;
    chosen.installer = true;
    oa::app::take_the_choice(chosen, game, demo, files, installer);
    OA_CHECK(game == oa::app::GameId::kingdoms);
    OA_CHECK(demo);
    OA_CHECK(files);
    OA_CHECK(installer);
}

void the_installs_record_each_flag() {
    const picker::Installs installs =
        oa::app::installs_present(true, false, true, false, true, "/games/Total Annihilation", {});
    OA_CHECK(installs.totala_full);
    OA_CHECK(!installs.kingdoms_full);
    OA_CHECK(installs.totala_demo);
    OA_CHECK(!installs.kingdoms_demo);
    OA_CHECK(installs.phone);
    OA_CHECK(installs.totala_folder == "/games/Total Annihilation");
    OA_CHECK(installs.kingdoms_folder.empty());
    const picker::Installs other =
        oa::app::installs_present(false, true, false, true, false, {}, "/games/Kingdoms");
    OA_CHECK(!other.totala_full);
    OA_CHECK(other.kingdoms_full);
    OA_CHECK(!other.totala_demo);
    OA_CHECK(other.kingdoms_demo);
    OA_CHECK(!other.phone);
    OA_CHECK(other.totala_folder.empty());
    OA_CHECK(other.kingdoms_folder == "/games/Kingdoms");
}

void the_line_names_every_control() {
    const picker::Screen found =
        picker::open(oa::app::installs_present(true, true, true, true, false));
    std::ostringstream out;
    oa::app::note_the_picker(out, found, false);
    OA_CHECK(
        out.str() ==
        "oa_choose_game neutral totala-play 410x44 kingdoms-play 410x44 totala-demo 410x44 "
        "Play the Demo kingdoms-demo 410x44 Play the Demo Found Found\n"
    );
    const picker::Screen missing =
        picker::open(oa::app::installs_present(false, false, false, false, false));
    std::ostringstream locate;
    oa::app::note_the_picker(locate, missing, false);
    OA_CHECK(
        locate.str() ==
        "oa_choose_game neutral totala-play 410x44 Locate… kingdoms-play 410x44 Locate… "
        "totala-demo 410x44 Play the Demo kingdoms-demo 410x44 Play the Demo Not found Not found\n"
    );
    std::ostringstream quiet;
    oa::app::note_the_picker(quiet, found, true);
    OA_CHECK(quiet.str().empty());
}

void missing_art_leaves_cards_empty() {
    picker::Screen screen = oa::app::open_game_picker({});
    oa::app::load_picker_art(screen, {}, {}, {}, {});
    OA_CHECK(!screen.cards[0].art.valid());
    OA_CHECK(!screen.cards[1].art.valid());
    oa::app::load_picker_art(
        screen,
        "/nonexistent/ta/folder",
        "/nonexistent/ta/demo",
        "/nonexistent/tak/folder",
        "/nonexistent/tak/demo"
    );
    OA_CHECK(!screen.cards[0].art.valid());
    OA_CHECK(!screen.cards[1].art.valid());
}

/// The eight colours of the fixture picture, by palette index.
constexpr std::array<std::array<uint8_t, 3>, 8> fixture_colours{{
    {{200, 10, 20}},
    {{10, 200, 30}},
    {{20, 30, 200}},
    {{250, 250, 10}},
    {{10, 240, 250}},
    {{240, 10, 250}},
    {{90, 90, 90}},
    {{250, 250, 250}},
}};

/// Writes a 4 by 2 PCX of eight colours, one per pixel, row by row.
void write_fixture_pcx(const std::filesystem::path& file) {
    constexpr int width = 4;
    constexpr int height = 2;
    std::vector<uint8_t> bytes(128, 0);
    bytes[0] = 10; // the PCX mark
    bytes[1] = 5;  // the version with a 256-colour map
    bytes[2] = 1;  // run-length rows
    bytes[3] = 8;  // bits per pixel
    bytes[8] = width - 1;
    bytes[10] = height - 1;
    bytes[65] = 1;     // one plane
    bytes[66] = width; // bytes per row
    bytes[68] = 1;     // a colour map
    for (int index = 0; index < width * height; ++index) {
        bytes.push_back(0xC1); // a run of one
        bytes.push_back(static_cast<uint8_t>(index));
    }
    bytes.push_back(0x0C);
    for (int entry = 0; entry < 256; ++entry)
        for (int channel = 0; channel < 3; ++channel)
            bytes.push_back(
                entry < 8 ? fixture_colours[static_cast<std::size_t>(entry)]
                                           [static_cast<std::size_t>(channel)]
                          : uint8_t{0}
            );
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

/// Writes an 8 by 8 JPEG of one colour.
void write_fixture_jpeg(const std::filesystem::path& file) {
    const std::vector<uint8_t> rgb = [] {
        std::vector<uint8_t> pixels;
        for (int i = 0; i < 64; ++i) {
            pixels.push_back(30);
            pixels.push_back(160);
            pixels.push_back(220);
        }
        return pixels;
    }();
    std::filesystem::create_directories(file.parent_path());
    std::FILE* out = std::fopen(file.string().c_str(), "wb");
    OA_CHECK(out != nullptr);
    if (out == nullptr)
        return;
    OA_CHECK(oa::formats::jpeg::encode(out, rgb, 8, 8, 95));
    std::fclose(out);
}

/// Each pixel of the fixture PCX, as straight-alpha RGBA.
void check_fixture_pcx_art(const picker::CardArt& art) {
    OA_CHECK(art.width == 4);
    OA_CHECK(art.height == 2);
    OA_CHECK(art.rgba.size() == 4U * 2U * 4U);
    if (art.rgba.size() != 4U * 2U * 4U)
        return;
    for (std::size_t index = 0; index < 8; ++index) {
        OA_CHECK(art.rgba[index * 4U + 0U] == fixture_colours[index][0]);
        OA_CHECK(art.rgba[index * 4U + 1U] == fixture_colours[index][1]);
        OA_CHECK(art.rgba[index * 4U + 2U] == fixture_colours[index][2]);
        OA_CHECK(art.rgba[index * 4U + 3U] == 255);
    }
}

/// The fixture JPEG, within the encoder's loss.
void check_fixture_jpeg_art(const picker::CardArt& art) {
    OA_CHECK(art.width == 8);
    OA_CHECK(art.height == 8);
    OA_CHECK(art.rgba.size() == 8U * 8U * 4U);
    if (art.rgba.size() != 8U * 8U * 4U)
        return;
    const auto near = [](uint8_t got, int want) { return got + 6 >= want && got <= want + 6; };
    const std::size_t last = (8U * 8U - 1U) * 4U;
    OA_CHECK(near(art.rgba[last + 0U], 30));
    OA_CHECK(near(art.rgba[last + 1U], 160));
    OA_CHECK(near(art.rgba[last + 2U], 220));
    OA_CHECK(art.rgba[last + 3U] == 255);
}

/// Each card takes its own game's art: Total Annihilation's menu backdrop
/// from a folder's bitmaps, Kingdoms' title screen from its anims, each
/// from the demo's folder when the full install has none, and Kingdoms'
/// first-screen picture when it has no title screen.
void art_comes_from_each_games_folder() {
    // A folder of this run's own, as copies of this test may run side by side.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() /
        ("oa-app-shell-picker-art-" + std::to_string(std::random_device{}()) + "-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::remove_all(root);
    write_fixture_pcx(root / "ta" / "bitmaps" / "frontendx.pcx");
    write_fixture_jpeg(root / "tak" / "anims" / "TitleScreen.jpg");
    write_fixture_pcx(root / "tak-demo" / "bitmaps" / "initscreen.pcx");
    write_fixture_pcx(root / "ta-demo" / "bitmaps" / "loadgame2bg.pcx");

    picker::Screen screen = oa::app::open_game_picker({});
    oa::app::load_picker_art(screen, root / "ta", {}, root / "tak", {});
    check_fixture_pcx_art(screen.cards[0].art);
    check_fixture_jpeg_art(screen.cards[1].art);

    // Only the demos: each card falls back to its demo's folder.
    picker::Screen demos = oa::app::open_game_picker({});
    oa::app::load_picker_art(
        demos, root / "missing", root / "ta-demo", root / "missing", root / "tak-demo"
    );
    check_fixture_pcx_art(demos.cards[0].art);
    check_fixture_pcx_art(demos.cards[1].art);

    // Total Annihilation alone: the Kingdoms card stays empty.
    picker::Screen one = oa::app::open_game_picker({});
    oa::app::load_picker_art(one, root / "ta", {}, {}, {});
    check_fixture_pcx_art(one.cards[0].art);
    OA_CHECK(!one.cards[1].art.valid());
    std::filesystem::remove_all(root);
}

/// The picker opens at its default window size, 1280 by 800 points.
void the_default_window_is_1280_by_800() {
    const picker::Screen screen = oa::app::open_game_picker({});
    OA_CHECK(screen.width == 1280);
    OA_CHECK(screen.height == 800);
}

/// The picker draws at the window's own pixels: a 2x window lays out the
/// same 1280 by 800 points as a 1x one, at twice the pixels.
void the_viewport_is_the_windows_own_pixels() {
    const kit::Viewport one = oa::app::picker_viewport(1280, 800, 1.0F);
    const kit::Frame one_frame = kit::frame_of(one);
    OA_CHECK(one.width == 1280 && one.height == 800);
    OA_CHECK(one.scale_percent == 100);
    OA_CHECK(one_frame.area.width == 1280 && one_frame.area.height == 800);

    const kit::Viewport two = oa::app::picker_viewport(2560, 1600, 2.0F);
    const kit::Frame two_frame = kit::frame_of(two);
    OA_CHECK(two.width == 2560 && two.height == 1600);
    OA_CHECK(two.scale_percent == 200);
    OA_CHECK(two_frame.area.width == 1280 && two_frame.area.height == 800);
}

void layout_point_scales_from_sdl_span() {
    OA_CHECK(oa::app::picker_layout_point(640.0F, 1280, 1280) == 640);
    OA_CHECK(oa::app::picker_layout_point(1280.0F, 1280, 2560) == 640);
    OA_CHECK(oa::app::picker_layout_point(320.4F, 1280, 0) == 320);
    OA_CHECK(oa::app::picker_layout_point(320.6F, 0, 1280) == 321);
}

void showing_the_picker_paints_the_band() {
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 4;
    surface.height = 4;
    surface.rgb.assign(48, 1);
    kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    const picker::Screen screen = oa::app::open_game_picker({});
    oa::app::show_the_picker(screen, canvas);
    const kit::Colour band = kit::colour::band.get();
    OA_CHECK(surface.rgb[0] == band.r);
    OA_CHECK(surface.rgb[1] == band.g);
    OA_CHECK(surface.rgb[2] == band.b);
}

void a_missing_demo_clears_only_that_game() {
    std::string kingdoms = "kingdoms";
    std::string ta = "totala";
    bool managed = true;
    std::string dir = "given";
    bool demo_route = false;
    oa::app::prepare_mounted_game(
        oa::app::GameId::totala, true, false, kingdoms, ta, managed, dir, demo_route
    );
    OA_CHECK(kingdoms == "kingdoms");
    OA_CHECK(ta.empty());
    OA_CHECK(!managed);
    OA_CHECK(dir.empty());
    OA_CHECK(!demo_route);

    kingdoms = "kingdoms";
    ta = "totala";
    managed = true;
    dir = "given";
    demo_route = false;
    oa::app::prepare_mounted_game(
        oa::app::GameId::kingdoms, false, true, kingdoms, ta, managed, dir, demo_route
    );
    OA_CHECK(kingdoms.empty());
    OA_CHECK(ta == "totala");
    OA_CHECK(managed);
    OA_CHECK(dir == "given");
    OA_CHECK(demo_route);

    kingdoms = "kingdoms";
    ta = "totala";
    managed = true;
    dir = "given";
    demo_route = true;
    oa::app::prepare_mounted_game(
        oa::app::GameId::totala, false, false, kingdoms, ta, managed, dir, demo_route
    );
    OA_CHECK(kingdoms == "kingdoms");
    OA_CHECK(ta == "totala");
    OA_CHECK(managed);
    OA_CHECK(dir == "given");
    OA_CHECK(!demo_route);
}

void a_demo_starts_when_it_was_chosen() {
    const std::filesystem::path empty;
    const std::filesystem::path demo = "demo";
    const std::filesystem::path full = "full";
    OA_CHECK(
        oa::app::starts_as_demo(
            true, true, oa::app::GameId::totala, full, demo, false, false, false, true
        )
    );
    OA_CHECK(!oa::app::starts_as_demo(
        true, false, oa::app::GameId::totala, empty, demo, true, false, false, false
    ));
    OA_CHECK(
        oa::app::starts_as_demo(
            false, false, oa::app::GameId::totala, empty, demo, true, false, false, false
        )
    );
    OA_CHECK(!oa::app::starts_as_demo(
        false, false, oa::app::GameId::totala, empty, demo, false, false, false, false
    ));
    OA_CHECK(
        oa::app::starts_as_demo(
            false, false, oa::app::GameId::totala, demo, demo, false, false, false, true
        )
    );
    OA_CHECK(!oa::app::starts_as_demo(
        false, false, oa::app::GameId::totala, full, demo, true, false, false, true
    ));
    OA_CHECK(
        oa::app::starts_as_demo(
            false, false, oa::app::GameId::kingdoms, empty, demo, false, true, false, true
        )
    );
    OA_CHECK(
        oa::app::starts_as_demo(
            false, false, oa::app::GameId::kingdoms, full, demo, false, false, true, false
        )
    );
    OA_CHECK(!oa::app::starts_as_demo(
        false, false, oa::app::GameId::kingdoms, full, demo, false, false, false, false
    ));
    OA_CHECK(!oa::app::starts_as_demo(
        false, false, oa::app::GameId::kingdoms, empty, demo, false, false, true, false
    ));
    OA_CHECK(!oa::app::starts_as_demo(
        false, false, oa::app::GameId::kingdoms, full, demo, false, false, true, true
    ));
    OA_CHECK(
        oa::app::starts_as_demo(
            true, true, oa::app::GameId::kingdoms, full, demo, false, false, false, true
        )
    );
}

void the_playing_folder_replaces_a_named_demo() {
    OA_CHECK(oa::app::use_playing_folder(false, false, true, false, true));
    OA_CHECK(!oa::app::use_playing_folder(true, false, true, false, true));
    OA_CHECK(!oa::app::use_playing_folder(false, true, true, false, true));
    OA_CHECK(!oa::app::use_playing_folder(false, false, false, false, true));
    OA_CHECK(!oa::app::use_playing_folder(false, false, true, false, false));
    OA_CHECK(oa::app::use_playing_folder(false, false, true, true, false));
    OA_CHECK(oa::app::use_playing_folder(false, false, false, true, true));
    OA_CHECK(!oa::app::use_playing_folder(false, false, false, true, false));
    OA_CHECK(oa::app::use_playing_folder(false, false, true, true, true));
}

} // namespace

int main() {
    art_comes_from_each_games_folder();
    the_default_window_is_1280_by_800();
    the_viewport_is_the_windows_own_pixels();
    opening_selects_the_neutral_set();
    each_kind_of_choice();
    the_choice_names_the_start();
    the_choice_is_copied();
    the_installs_record_each_flag();
    the_line_names_every_control();
    missing_art_leaves_cards_empty();
    layout_point_scales_from_sdl_span();
    showing_the_picker_paints_the_band();
    a_missing_demo_clears_only_that_game();
    a_demo_starts_when_it_was_chosen();
    the_playing_folder_replaces_a_named_demo();
    return oa::test::check_exit_status();
}
