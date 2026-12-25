// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell opens the picker in the neutral tones and turns each kind of
// choice into the start that follows.
#include "oa/app/shell/game_picker.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>

namespace {

namespace picker = oa::ui::game_picker;
namespace kit = oa::ui::kit;

void opening_selects_the_setups_set() {
    kit::set_active_tone_set(kit::ToneSet::neutral);
    const picker::Screen screen = oa::app::open_game_picker({});
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::total_annihilation);
    OA_CHECK(screen.tone == kit::ToneSet::total_annihilation);
    OA_CHECK(std::string_view(screen.id) == "oa_choose_game");
    OA_CHECK(screen.control_count == 5);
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

/// What a machine holds, in the order the picker takes it.
std::array<oa::app::PickerInstall, oa::app::picker_games> found(
    const std::filesystem::path& totala,
    const std::filesystem::path& kingdoms,
    bool totala_demo,
    bool kingdoms_demo
) {
    return {{{totala, totala_demo}, {kingdoms, kingdoms_demo}}};
}

void the_installs_record_each_flag() {
    const picker::Installs installs =
        oa::app::installs_present(found("/games/Total Annihilation", {}, true, false), {}, true);
    OA_CHECK(installs.totala_full);
    OA_CHECK(!installs.kingdoms_full);
    OA_CHECK(installs.totala_demo);
    OA_CHECK(!installs.kingdoms_demo);
    OA_CHECK(installs.phone);
    const picker::Installs other =
        oa::app::installs_present(found({}, "/games/Kingdoms", false, true), {}, false);
    OA_CHECK(!other.totala_full);
    OA_CHECK(other.kingdoms_full);
    OA_CHECK(!other.totala_demo);
    OA_CHECK(other.kingdoms_demo);
    OA_CHECK(!other.phone);
}

void the_line_names_every_control() {
    const picker::Screen all =
        picker::open(oa::app::installs_present(found("/ta", "/kingdoms", true, true), {}, false));
    std::ostringstream out;
    oa::app::note_the_picker(out, all, false);
    OA_CHECK(
        out.str() ==
        "oa_choose_game totala-play 410x44 kingdoms-play 410x44 quit 52x44 Quit Found Found\n"
    );
    const picker::Screen missing =
        picker::open(oa::app::installs_present(found({}, {}, false, false), {}, false));
    std::ostringstream locate;
    oa::app::note_the_picker(locate, missing, false);
    OA_CHECK(
        locate.str() == "oa_choose_game totala-play 410x44 Locate… kingdoms-play 410x44 Locate… "
                        "totala-demo 410x44 Play the Demo kingdoms-demo 410x44 Play the Demo "
                        "quit 52x44 Quit Not found Not found\n"
    );
    std::ostringstream quiet;
    oa::app::note_the_picker(quiet, all, true);
    OA_CHECK(quiet.str().empty());
}

/// Tells whether a picture's pixel is within the JPEG's loss of a colour.
bool near(const picker::CardArt& art, std::size_t x, std::size_t y, std::array<int, 3> want) {
    const std::size_t at = (y * art.width + x) * 4U;
    for (std::size_t channel = 0; channel < 3; ++channel)
        if (std::abs(int{art.rgba[at + channel]} - want[channel]) > 24)
            return false;
    return art.rgba[at + 3U] == 255;
}

/// Each card shows its own game's whole main menu in every state of the
/// machine, and the logo is the app icon. The colours are the menus' own:
/// the steel plate right of Total Annihilation's name and the parchment
/// beside Kingdoms'.
void every_state_shows_both_menus_and_the_logo() {
    struct State {
        bool totala_full, kingdoms_full, totala_demo, kingdoms_demo;
    };

    for (const State& state :
         {State{false, false, false, false},
          State{true, false, false, false},
          State{true, true, false, false},
          State{false, false, true, true}}) {
        const picker::Screen screen = oa::app::open_game_picker(
            oa::app::installs_present(
                found(
                    state.totala_full ? "/ta" : "",
                    state.kingdoms_full ? "/kingdoms" : "",
                    state.totala_demo,
                    state.kingdoms_demo
                ),
                {},
                false
            )
        );
        for (const picker::Card& card : screen.cards) {
            OA_CHECK(card.art.valid());
            OA_CHECK(card.art.width == 640 && card.art.height == 480);
        }
        if (!screen.cards[0].art.valid() || !screen.cards[1].art.valid())
            return;
        OA_CHECK(near(screen.cards[0].art, 480, 308, {128, 167, 183}));
        OA_CHECK(near(screen.cards[1].art, 569, 329, {156, 140, 115}));
        OA_CHECK(screen.logo.valid());
        OA_CHECK(screen.logo.width == 256 && screen.logo.height == 256);
    }
    // Small enough to carry in the program.
    OA_CHECK(oa::app::totala_menu_jpeg().size() < 200'000);
    OA_CHECK(oa::app::kingdoms_menu_jpeg().size() < 200'000);
}

/// The picker opens at its default window size, 1280 by 800 points.
void the_default_window_is_1280_by_800() {
    const picker::Screen screen = oa::app::open_game_picker({});
    OA_CHECK(screen.width == 1280);
    OA_CHECK(screen.height == 800);
}

void layout_point_scales_from_sdl_span() {
    // One to one, a window of twice the pixels, and a layout of 2 pixels a point.
    OA_CHECK(oa::app::picker_layout_point(640.0F, 1280, 1280, 100, 0) == 640);
    OA_CHECK(oa::app::picker_layout_point(640.0F, 1280, 2560, 100, 0) == 1280);
    OA_CHECK(oa::app::picker_layout_point(640.0F, 1280, 2560, 200, 0) == 640);
    // A finger's place is a share of the window.
    OA_CHECK(oa::app::picker_layout_point(0.5F, 1, 1920, 200, 0) == 480);
    // The layout starts right of a part the system keeps clear.
    OA_CHECK(oa::app::picker_layout_point(640.0F, 1280, 1280, 100, 40) == 600);
    OA_CHECK(oa::app::picker_layout_point(320.4F, 0, 1280, 100, 0) == 320);
}

void showing_the_picker_paints_the_ground() {
    kit::set_active_tone_set(kit::ToneSet::neutral);
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 120;
    surface.height = 120;
    surface.rgb.assign(std::size_t{120} * 120 * 3, 1);
    kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    const picker::Screen screen = oa::app::open_game_picker({});
    oa::app::show_the_picker(screen, canvas);
    // Left of the cards and under the header.
    const std::size_t at = (std::size_t{110} * 120 + 6) * 3;
    const kit::Colour ground = kit::colour::panel.get();
    OA_CHECK(surface.rgb[at] == ground.r);
    OA_CHECK(surface.rgb[at + 1] == ground.g);
    OA_CHECK(surface.rgb[at + 2] == ground.b);
}

/// A card names a place as the setup does: the player's own folder by its
/// name, another place under the home folder from ~, and only one outside it
/// by its whole path.
void a_place_is_worded_as_in_the_setup() {
    const oa::app::PickerPlaces places{"/home/play", "/home/play/Documents"};
    OA_CHECK(
        oa::app::picker_place("/home/play/Documents/Open Annihilation/Games/totala", places) ==
        "Documents › Open Annihilation"
    );
    OA_CHECK(oa::app::picker_place("/home/play/Games/TA", places) == "~/Games/TA");
    OA_CHECK(oa::app::picker_place("/media/disc", places) == "/media/disc");
    OA_CHECK(oa::app::picker_place({}, places).empty());
    OA_CHECK(oa::app::picker_place("/media/disc", {}) == "/media/disc");
    const picker::Installs installs = oa::app::installs_present(
        found("/home/play/Documents/Open Annihilation/Games/totala", "/home/play/k", false, false),
        places,
        false
    );
    OA_CHECK(installs.totala_folder == "Documents › Open Annihilation");
    OA_CHECK(installs.kingdoms_folder == "~/k");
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
    the_default_window_is_1280_by_800();
    opening_selects_the_setups_set();
    each_kind_of_choice();
    the_choice_names_the_start();
    the_choice_is_copied();
    the_installs_record_each_flag();
    the_line_names_every_control();
    every_state_shows_both_menus_and_the_logo();
    layout_point_scales_from_sdl_span();
    showing_the_picker_paints_the_ground();
    a_place_is_worded_as_in_the_setup();
    the_playing_folder_replaces_a_named_demo();
    return oa::test::check_exit_status();
}
