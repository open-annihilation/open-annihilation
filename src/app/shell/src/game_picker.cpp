// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, in the neutral tones, and where that choice starts.
#include "oa/app/shell/game_picker.hpp"

#include "oa/app/shell/tone_for_game.hpp"
#include "oa/ui/kit/canvas.hpp"

#include <ostream>

namespace oa::app {

oa::ui::game_picker::Screen open_game_picker(const oa::ui::game_picker::Installs& installs) {
    select_tone_set(nullptr);
    return oa::ui::game_picker::open(installs);
}

PickerLaunch launch_for(oa::ui::game_picker::Action action) {
    using oa::ui::game_picker::Action;
    PickerLaunch launch;
    switch (action) {
    case Action::play_totala:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::totala;
        break;
    case Action::play_kingdoms:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::play_totala_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::totala;
        launch.demo = true;
        break;
    case Action::play_kingdoms_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::kingdoms;
        launch.demo = true;
        break;
    case Action::locate_totala:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = PickerGame::totala;
        break;
    case Action::locate_kingdoms:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::installer_totala:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = PickerGame::totala;
        break;
    case Action::installer_kingdoms:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::cancel:
        launch.kind = PickerLaunch::Kind::cancel;
        break;
    case Action::none:
        launch.kind = PickerLaunch::Kind::stay;
        break;
    }
    return launch;
}

oa::ui::game_picker::Installs installs_present(
    bool totala_full, bool kingdoms_full, bool totala_demo, bool kingdoms_demo, bool phone
) {
    oa::ui::game_picker::Installs installs;
    installs.totala_full = totala_full;
    installs.kingdoms_full = kingdoms_full;
    installs.totala_demo = totala_demo;
    installs.kingdoms_demo = kingdoms_demo;
    installs.phone = phone;
    return installs;
}

void note_the_picker(std::ostream& out, const oa::ui::game_picker::Screen& screen, bool quiet) {
    if (quiet)
        return;
    namespace picker = oa::ui::game_picker;
    out << screen.id << " neutral";
    for (int index = 0; index < screen.control_count; ++index) {
        const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
        out << ' ' << control.id << ' ' << control.width << 'x' << control.height;
        const std::string_view caption = picker::caption_english(control.caption);
        if (caption != "Play")
            out << ' ' << caption;
    }
    for (const picker::Card& card : screen.cards)
        out << ' ' << picker::state_english(card.presence);
    out << '\n';
}

void show_the_picker(const oa::ui::game_picker::Screen& screen, const oa::ui::kit::Canvas& canvas) {
    oa::ui::game_picker::draw(screen, canvas);
}

PickerChoice choice_from(const PickerLaunch& launch) {
    PickerChoice choice;
    choice.start.game = launch.game == PickerGame::kingdoms ? GameId::kingdoms : GameId::totala;
    choice.start.demo = launch.demo;
    choice.start.files = launch.kind == PickerLaunch::Kind::game_files;
    choice.start.installer = launch.kind == PickerLaunch::Kind::installer;
    if (launch.kind == PickerLaunch::Kind::stay)
        choice.kind = PickerChoice::Kind::stay;
    else if (launch.kind == PickerLaunch::Kind::cancel)
        choice.kind = PickerChoice::Kind::cancel;
    else
        choice.kind = PickerChoice::Kind::ready;
    return choice;
}

void take_the_choice(
    const ChosenStart& chosen, GameId& game, bool& demo, bool& files, bool& installer
) {
    game = chosen.game;
    demo = chosen.demo;
    files = chosen.files;
    installer = chosen.installer;
}

bool starts_as_demo(
    bool ask,
    bool picked_demo,
    GameId game,
    const std::filesystem::path& game_dir,
    const std::filesystem::path& ta_demo,
    bool last_ta_demo,
    bool last_tak_demo,
    bool forced,
    bool kingdoms_present
) {
    const bool ta_demo_selected = game_dir.empty() ? last_ta_demo : game_dir == ta_demo;
    const bool kingdoms_demo_selected =
        last_tak_demo || (forced && !game_dir.empty() && !kingdoms_present);
    return (ask && picked_demo) || (!ask && ((game == GameId::totala && ta_demo_selected) ||
                                             (game == GameId::kingdoms && kingdoms_demo_selected)));
}

bool use_playing_folder(bool kingdoms, bool switched, bool ask, bool demo, bool dir_empty) {
    return !kingdoms && !switched && (ask || demo) && (dir_empty || (ask && demo));
}

} // namespace oa::app
