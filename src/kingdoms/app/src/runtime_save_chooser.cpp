// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved games chooser over a menu or a battle: opening it for a save or
// a load, its input, its drawing and what follows its answer.

#include "runtime_calls.hpp"

#include "oa/kingdoms/ui/frontend/player_folders.hpp"

namespace oa::kingdoms::app {

namespace {

/// Shows the game's own box for a Load that finds no saved games, a file it
/// refuses or a name that Save cannot take, over the screen or the battle it was
/// pressed in. Over a battle the box stands in the middle of the battlefield.
///
/// @param chooser_shown whether the picture behind the box holds the chooser
void tell_in_box(Runtime& runtime, const std::string& message, bool chooser_shown) {
    constexpr int32_t in_battle = 3;
    ui::screens_dialogs::Request request{"ok", message, runtime.options.language()};
    if (runtime.showing_battle) {
        request.phase = in_battle;
        // Behind a chooser or the battle's menu the panel is blank already.
        if (!chooser_shown && !battle_menu_open(*runtime.battle)) {
            auto problem = draw_behind_message(*runtime.battle, *runtime.store, *runtime.frame);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                return;
            }
            runtime.under_cursor.clear();
        }
        runtime.paused = std::make_unique<PausedBattle>(runtime);
        // The box dims a chooser it covers, and the battle only once.
        runtime.paused->dimmed = runtime.paused->dimmed && !chooser_shown;
        runtime.menu = runtime.paused->menu;
        runtime.menu->point(runtime.battle_x, runtime.battle_y);
        runtime.composed = runtime.paused->background;
    } else if (!compose_menu(runtime))
        return;
    (void)show_message(runtime, request);
}

/// Tells what the chooser has to say, and dismisses it once it is answered, with the
/// battle's menu it was opened from. With no saved games there was no chooser, and the
/// menu stays.
void finish_chooser(Runtime& runtime) {
    const auto action = runtime.chooser->action();
    const std::string message = runtime.chooser->take_notice();
    if (action == Chooser::Action::none) {
        if (message.empty())
            return;
        // The box covers the chooser, which goes on once it is answered.
        runtime.pending.push_back(message);
        runtime.dragging = false;
        tell_in_box(runtime, message, true);
        return;
    }
    const bool no_saves = message == "NO_SAVED_GAMES";
    if (action == Chooser::Action::corrupt)
        refuse_save(runtime, damaged_save);
    else if (!message.empty())
        runtime.pending.push_back(message);
    const int32_t x = runtime.menu ? runtime.menu->pointer_x() : 0;
    const int32_t y = runtime.menu ? runtime.menu->pointer_y() : 0;
    const bool on_box = runtime.chooser->covers(x, y);
    runtime.chooser.reset();
    runtime.dragging = false;
    if (!runtime.showing_battle && runtime.menu)
        runtime.menu->uncover(x, y, on_box);
    // A file that cannot be loaded ends what it was chosen in, and its box stands over
    // the main menu.
    if (runtime.refused_save == damaged_save) {
        if (runtime.showing_battle)
            release_battle(runtime);
        leave_to_main_menu(runtime);
    } else if (!no_saves)
        leave_battle_menu(runtime);
    if (no_saves)
        tell_in_box(runtime, message, false);
    else if (!runtime.refused_save.empty())
        tell_in_box(runtime, std::exchange(runtime.refused_save, {}), true);
}

} // namespace

namespace runtime_calls {

void refuse_save(Runtime& runtime, std::string message) {
    runtime.pending.push_back(message);
    runtime.refused_save = std::move(message);
}

bool draw_chooser(Runtime& runtime, Frame& frame) {
    if (runtime.chooser) {
        // The picture of a battle that waits behind a menu is dark already.
        if (!runtime.paused)
            dim_frame(frame);
        auto panel = runtime.chooser->panel();
        auto error = draw_panel(*runtime.store, panel, frame, runtime.pictures);
        if (!error.empty()) {
            fail(runtime, std::move(error));
            return false;
        }
        const auto radar = runtime.chooser->radar();
        for (const auto& item : panel.children) {
            if (item.kind == formats::gui::Kind::group_box && item.active)
                highlight_row(frame, item.x, item.width, item);
            if (item.name.text != "RadarView" || radar.empty() || item.width < 2 || item.height < 2)
                continue;
            // The map leaves the last column and row of its control to the box's picture.
            const auto width = runtime.chooser->radar_width();
            const auto height = static_cast<int32_t>(radar.size()) / width;
            present::output::draw_picture(
                frame,
                scale_menu_picture({width, height, radar.data()}, item.width - 1, item.height - 1),
                item.x,
                item.y
            );
        }
        auto controls =
            draw_controls(*runtime.store, panel, frame, runtime.pictures, runtime.version);
        if (!controls.problem.empty()) {
            fail(runtime, std::move(controls.problem));
            return false;
        }
    }
    return true;
}

bool chooser_event(Runtime& runtime, const MenuEvent& event) {
    ui::gui::WindowMessage message{};
    if (!chooser_message(event, runtime.dragging, message))
        return false;
    if (!runtime.battle && event.kind == MenuEvent::Kind::move)
        runtime.menu->point(event.x, event.y);
    runtime.chooser->input(message, {event.shift, event.primary});
    // Load replaces the battle that received the last mouse motion.
    if (runtime.chooser->action() == Chooser::Action::load && runtime.showing_battle &&
        runtime.battle)
        track_menu_pointer(*runtime.battle, runtime.battle_x, runtime.battle_y, event.focused);
    finish_chooser(runtime);
    return true;
}

ui::gui::panel::TextMeasure control_text_width(Runtime& runtime) {
    return [&runtime](const formats::gui::Widget& control, const std::string& text) {
        present::surface::Frame frame(1, 1);
        return runtime.pictures.text_width(*runtime.store, frame, control.font.name.text, text);
    };
}

void open_chooser(Runtime& runtime, std::string_view button) {
    SaveSession session;
    if (runtime.saves) {
        session = *runtime.saves;
        session.mode = runtime.pause_mode;
    } else {
        session.folder = campaign_players_folder(runtime);
        session.mode = runtime.pause_mode;
        if (runtime.in_room) {
            runtime.pending.emplace_back("This battle has no handler for " + std::string(button));
            return;
        }
        if (runtime.story) {
            session.mode = SaveMode::campaign;
            session.player = runtime.story->journal.player();
            session.chapter = [&runtime](std::string_view book, std::string_view mission) {
                return runtime.story->find_chapter(*runtime.store, book, mission).has_value();
            };
            if (session.player.empty() || session.player.front() == '.' ||
                session.player.find_first_of("/\\:") != std::string::npos) {
                runtime.pending.emplace_back("Invalid saved game profile name.");
                return;
            }
            session.folder = ui::frontend::players::folder_of(session.folder, session.player);
            session.installed = runtime.story->journal.installed_folder();
        } else {
            // Saves that are no chapters lie beside the players' folders. A launch that isolates
            // its players reads none of the installed game's.
            if (runtime.profiles.empty())
                session.installed = ui::frontend::players::folder_of(runtime.folder, "SavedGames");
            if (runtime.battle)
                session.mode = SaveMode::skirmish;
        }
        session.accept = [&runtime](const SaveRequest& request) {
            const auto path = oa::platform::path_to_utf8(request.path);
            if (request.loading && !resume_file_readable(path.c_str())) {
                refuse_save(runtime, damaged_save);
                return;
            }
            if (runtime.story) {
                if (request.loading) {
                    (void)start_chapter(runtime, path.c_str());
                    return;
                }
                if (runtime.battle && save_chapter(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved chapter to " + path);
                else
                    runtime.pending.emplace_back("Could not save chapter to " + path);
                return;
            }
            if (!request.loading && runtime.battle) {
                if (save_match(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved battle to " + path);
                else
                    runtime.pending.emplace_back("Could not save battle to " + path);
                return;
            }
            if (request.loading) {
                resume_skirmish(runtime, path.c_str());
                return;
            }
            const char* mode = request.mode == SaveMode::campaign      ? "campaign"
                               : request.mode == SaveMode::multiplayer ? "multiplayer"
                                                                       : "skirmish";
            runtime.pending.emplace_back(std::string("OA save ") + mode + " " + path);
            runtime.pending.emplace_back("The preview has no battle to save or resume.");
        };
    }
    // The skirmish setup loads skirmish saves, even when the caller supplied a session
    // for another kind of battle.
    if (runtime.in_setup && !runtime.battle)
        session.mode = SaveMode::skirmish;
    if (runtime.showing_battle && runtime.frame) {
        session.battle_width = runtime.frame->width();
        session.battle_height = runtime.frame->height();
    }
    session.text_width = control_text_width(runtime);
    session.sound = box_sound(runtime);
    if (!runtime.showing_battle && runtime.menu)
        runtime.menu->cover();
    runtime.chooser = std::make_unique<Chooser>(*runtime.store, std::move(session), button);
    if (runtime.chooser->action() == Chooser::Action::none)
        runtime.pending.emplace_back(
            button == "LoadGame" ? "OA screen loadgame" : "OA screen savegame"
        );
    finish_chooser(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
