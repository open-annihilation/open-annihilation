// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved games chooser over a menu or a battle: opening it for a save or
// a load, its input, its drawing and what follows its answer.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace {

/// Shows the game's own box for a Load that finds no saved games, or a file it
/// refuses, over the screen or the battle it was pressed in. Over a battle the
/// box stands in the middle of the battlefield.
///
/// @param chooser_shown whether the picture behind the box holds the chooser
void tell_in_box(Runtime& runtime, const std::string& message, bool chooser_shown) {
    constexpr int32_t in_battle = 3;
    ui::screens_dialogs::Request request{"ok", message, runtime.options.language()};
    if (runtime.showing_battle) {
        request.phase = in_battle;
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

/// Dismiss the chooser while retaining the underlying battle hold.
void finish_chooser(Runtime& runtime) {
    const auto action = runtime.chooser->action();
    if (action == Chooser::Action::none)
        return;
    const std::string message = runtime.chooser->notice();
    const bool no_saves = message == "NO_SAVED_GAMES";
    if (!message.empty()) {
        if (runtime.story && !runtime.battle && !no_saves) {
            runtime.story->show_notice(message);
            runtime.pending.push_back(runtime.story->notice);
        } else
            runtime.pending.push_back(message);
    }
    runtime.chooser.reset();
    runtime.dragging = false;
    if (!runtime.showing_battle && runtime.menu)
        runtime.menu->uncover(runtime.menu->pointer_x(), runtime.menu->pointer_y());
    if (action == Chooser::Action::corrupt && !runtime.battle && !runtime.story &&
        !runtime.skirmish)
        close_panel(runtime);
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
        auto radar = runtime.chooser->radar();
        const auto stride = runtime.chooser->radar_width();
        for (const auto& item : panel.children) {
            const bool map = item.name.text == "RadarView" && !radar.empty();
            if (!map && !(item.name.text == "FileName" && item.active))
                continue;
            for (int y = 0; y < item.height; ++y) {
                for (int x = 0; x < item.width; ++x) {
                    const int px = x + item.x, py = y + item.y;
                    if (px < 0 || px >= frame.width() || py < 0 || py >= frame.height())
                        continue;
                    auto& dest =
                        frame.pixels()[static_cast<std::ptrdiff_t>(py) * frame.stride() + px];
                    if (map) {
                        const auto pitch = static_cast<size_t>(stride);
                        const auto row = static_cast<size_t>(y) * (radar.size() / pitch) /
                                         static_cast<size_t>(item.height);
                        dest = radar
                            [row * pitch +
                             static_cast<size_t>(x) * pitch / static_cast<size_t>(item.width)];
                    } else {
                        const auto colour = present::palette::pack_opaque(190, 175, 90);
                        dest = static_cast<uint16_t>(
                            ((dest >> 1) & 0x3def) + ((colour >> 1) & 0x3def)
                        );
                    }
                }
            }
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
    runtime.chooser->input(message);
    // Load replaces the battle that received the last mouse motion.
    if (runtime.chooser->action() == Chooser::Action::load && runtime.showing_battle &&
        runtime.battle)
        track_menu_pointer(*runtime.battle, runtime.battle_x, runtime.battle_y, event.focused);
    finish_chooser(runtime);
    return true;
}

void open_chooser(Runtime& runtime, std::string_view button) {
    SaveSession session;
    if (runtime.saves) {
        session = *runtime.saves;
        session.mode = runtime.pause_mode;
    } else {
        const auto& game = oa::platform::kingdoms();
        // The demo counts its saves in its own folder (demo.cpp), so `--user-folder` moves only
        // the full game's.
        session.folder = runtime.demo
                             ? oa::platform::preferences::default_user_folder() /
                                   game.demo_bundle_id / oa::platform::application().saves_folder
                             : player_saves_folder(runtime, game.id);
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
            session.folder /= oa::platform::path_from_utf8(session.player);
        } else if (runtime.battle) {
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
