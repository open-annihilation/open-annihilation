// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved games chooser over a menu or a battle: opening it for a save or
// a load, its input, its drawing and what follows its answer.

#include "runtime_calls.hpp"
#include "brain_shadow.hpp"
#include "match_setup.hpp"
#include "package_checks.hpp"

#include "oa/app/content/save_notes.hpp"
#include "oa/app/shell/expansion_entry.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/save_bank/replace.hpp"
#include "oa/ui/library/content_question.hpp"

#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include <exception>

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

namespace saves = oa::data::saves;
namespace content = oa::app::content;
namespace library = oa::ui::library;

/// Lists the expansion that this installation plays.
oa::data::content_bundles::ContentChoice playing_content(const Runtime& runtime) {
    const auto& game = oa::platform::kingdoms();
    oa::data::content_bundles::ContentChoice choice;
    choice.base_game = game.id;
    if (runtime.oa_screens->details.expansion && iron_plague_installed(runtime))
        choice.expansions.emplace_back(game.expansions.front().id);
    return choice;
}

/// Returns the note a save of the battle gets: the names of its computer
/// players and the expansion.
std::string battle_note(const Runtime& runtime) {
    const auto choice = playing_content(runtime);
    auto record =
        saves::content_record_from(choice.base_game, choice.expansions, listed_mod(runtime).name);
    record.brains = played_brains(runtime.battle->state->brain_match.get());
    return saves::content_record_text(record);
}

/// Writes the battle to a file with its note beside it. The files that are
/// there stay whole until both new ones are complete.
///
/// @param path UTF-8 file selected in the saved game chooser
/// @return whether the battle was written
bool save_noted_battle(Runtime& runtime, const char* path) {
    oa::data::save_bank::FileSink files{};
    files.context = &runtime;
    files.write_file = [](void* context, const char* name, const uint8_t* data, std::size_t size) {
        const auto file = oa::platform::path_from_utf8(name);
        return oa::data::save_bank::replace_save(
            file,
            {data, size},
            content::beside(file),
            battle_note(*static_cast<const Runtime*>(context))
        );
    };
    return save_match(*runtime.battle, path, &files);
}

/// Finds a playable copy with the exact rules recorded in the save.
std::filesystem::path matching_mod(const Runtime& runtime, const saves::SavedMod& saved) {
    const auto* profile = runtime.services.request.profile;
    if (!profile)
        return {};
    const auto values = prefs::load(*profile);
    for (const auto& folder : mod_folders(runtime)) {
        oa::app::ModChoice choice;
        choice.folder = folder;
        choice.preferences = &values;
        choice.game = oa::data::mod_profile::kingdoms_base_game_id;
        const auto resolved = oa::app::resolve_folder_profile({folder, runtime.folder}, choice);
        if (resolved.profile && played_mod_of(resolved.profile.get()) == saved)
            return folder;
    }
    return {};
}

/// Returns to the same list on Back or Cancel.
void back_to_saves(Runtime& runtime) {
    open_chooser(runtime, "LoadGame");
}

/// Resumes the battle or reports a problem found after the chooser closed.
void load_after_answer(
    Runtime& runtime, const std::filesystem::path& path, std::span<const int32_t> failed = {}
) {
    const auto file = oa::platform::path_to_utf8(path);
    if (runtime.story)
        (void)start_chapter(runtime, file.c_str());
    else
        resume_skirmish(runtime, file.c_str(), failed);
    if (!runtime.refused_save.empty())
        tell_in_box(runtime, std::exchange(runtime.refused_save, {}), false);
}

/// Checks a saved game's requirements before releasing the current battle.
bool ask_about_save(Runtime& runtime, const std::filesystem::path& path) {
    const auto file = oa::platform::path_to_utf8(path);
    auto bank = data::persist::save_open_kingdoms_saved_game(
        file.c_str(), oa::data::save_bank::stdio_file_source()
    );
    if (!bank)
        return false;
    const auto mod = saves::save_read_mod(bank.get());
    auto saved = saves::content_record_from_text(content::read_note(content::beside(path)));
    auto now = playing_content(runtime);
    now.command_line =
        !runtime.mod_file.empty() || (runtime.launch && runtime.launch->mod_from_command_line);
    std::vector<std::string_view> copied{now.base_game};
    for (const auto& expansion : now.expansions)
        copied.push_back(expansion);
    auto gap = saves::content_gap(saved, now, copied);
    std::filesystem::path folder;
    if (gap.needed) {
        gap.focus = library::shown_bundle_names(gap.focus_ids);
    } else if (mod && played_mod_of(runtime.latest_profile.get()) != mod) {
        if (!now.command_line)
            folder = matching_mod(runtime, *mod);
        if (!saved.present)
            saved = saves::content_record_from(now.base_game, now.expansions, mod->name);
        saved.mod = mod->name.empty() ? mod->id : mod->name;
        gap.needed = true;
        gap.focus = saved.mod;
        gap.can_switch = !folder.empty();
        if (!gap.can_switch)
            gap.block = now.command_line ? saves::ContentBlock::command_line
                                         : saves::ContentBlock::not_copied;
    }
    if (gap.needed) {
        const auto current =
            saves::content_record_from(now.base_game, now.expansions, listed_mod(runtime).name);
        auto question = library::content_switch_question(
            library::column_of(saved),
            library::column_of(current),
            oa::platform::path_to_utf8(path.stem()),
            gap
        );
        const auto turn_on = question.primary_button;
        runtime.oa_screens->prompt(
            std::move(question), [&runtime, path, folder, turn_on](int32_t button) {
                if (!folder.empty() && button == turn_on)
                    runtime.oa_screens->switch_for_load(folder, path);
                else
                    back_to_saves(runtime);
            }
        );
        return true;
    }
    // From the menu there is no match to start a brain in. Loading finds out.
    std::vector<int32_t> failed;
    if (!saved.brains.empty() && runtime.battle && runtime.battle->state) {
        auto sources = brain_sources(*runtime.battle->state);
        sources.profile = runtime.latest_profile.get();
        sources.expansions = now.expansions;
        sources.map_name = map_stem(saved_map_name(*bank));
        sources.packages_folder = packages_folder(runtime);
        try_in_match(*runtime.battle->state, [&] {
            failed = failed_brains(saved.brains, std::move(sources));
        });
    }
    return offer_built_in(runtime, path, std::move(failed));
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
    } else if (!no_saves && !runtime.oa_screens->modal())
        // A question about the save keeps the menu, which holds the battle still.
        leave_battle_menu(runtime);
    if (no_saves)
        tell_in_box(runtime, message, false);
    else if (!runtime.refused_save.empty())
        tell_in_box(runtime, std::exchange(runtime.refused_save, {}), true);
}

} // namespace

namespace runtime_calls {

bool offer_built_in(
    Runtime& runtime, const std::filesystem::path& path, std::vector<int32_t> failed
) {
    namespace brain = oa::data::brain_library;
    const auto saved = saves::content_record_from_text(content::read_note(content::beside(path)));
    std::vector<brain::Seat> seats;
    for (const auto& item : saved.brains)
        seats.push_back(
            {.place = item.player, .brain = item.id, .version = item.version, .name = item.name}
        );
    auto question =
        content::missing_brain_question(seats, seat_brains(packages_folder(runtime)), failed);
    if (!question)
        return false;
    const auto load = question->primary_button;
    runtime.oa_screens->prompt(
        std::move(*question), [&runtime, path, load, failed = std::move(failed)](int32_t button) {
            if (button == load)
                load_after_answer(runtime, path, failed);
            else
                back_to_saves(runtime);
        }
    );
    return true;
}

void resume_switched_save(Runtime& runtime) {
    const auto path = std::exchange(runtime.services.pending_load, {});
    if (path.empty())
        return;
    const auto file = oa::platform::path_to_utf8(path);
    auto bank = data::persist::save_open_kingdoms_saved_game(
        file.c_str(), oa::data::save_bank::stdio_file_source()
    );
    if (bank && bank_open_account(bank.get(), "Summary") &&
        bank_get_int(bank.get(), "Gametype", 0) == 1) {
        runtime.options.set_text(
            "GameOptions", "FavoriteUser", oa::platform::path_to_utf8(path.parent_path().filename())
        );
        if (!open_story(runtime, {}) || !runtime.story)
            return;
        auto& journal = runtime.story->journal;
        if (journal.screen == Screen::choice) {
            journal.click("OK");
            bind_adventure(runtime);
        }
        if (journal.screen != Screen::book || !show_chapter(runtime))
            return;
    } else if (!open_setup(runtime, kSkirmishScreen))
        return;
    if (!ask_about_save(runtime, path))
        load_after_answer(runtime, path);
}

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

bool type_save_name(Runtime& runtime, std::string_view text) {
    constexpr std::string_view last_keyed = "\xc3\xbf";
    const auto keyed = ui::gui::letter_keys(last_keyed).front();
    bool typed = false;
    for (const auto key : ui::gui::letter_keys(text)) {
        // ASCII and the letters up to this one have come as their own keys.
        if (key <= keyed)
            continue;
        runtime.chooser->input({ui::gui::window_codes().key_down, key}, {});
        typed = true;
    }
    return typed;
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
            if (request.loading && ask_about_save(runtime, request.path))
                return;
            if (request.loading) {
                if (runtime.story)
                    (void)start_chapter(runtime, path.c_str());
                else
                    resume_skirmish(runtime, path.c_str());
                return;
            }
            if (runtime.story || runtime.battle) {
                bool written = false;
                try {
                    written = runtime.battle && save_noted_battle(runtime, path.c_str());
                } catch (const std::exception& error) {
                    runtime.pending.emplace_back(error.what());
                }
                const auto name = oa::platform::path_to_utf8(request.path.filename());
                using oa::data::languages::interface_text;
                if (!written) {
                    runtime.pending.emplace_back(
                        (runtime.story ? "Could not save chapter to "
                                       : "Could not save battle to ") +
                        path
                    );
                    refuse_save(
                        runtime,
                        oa::app::fill_entry_token(
                            interface_text("Could not save {name}"), "{name}", name
                        )
                    );
                    return;
                }
                runtime.pending.emplace_back(
                    (runtime.story ? "Saved chapter to " : "Saved battle to ") + path
                );
                const auto saved =
                    oa::app::fill_entry_token(interface_text("Saved {name}"), "{name}", name);
                auto& state = *runtime.battle->state;
                leader_board_hooks(state).announce(&state, saved.c_str());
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
