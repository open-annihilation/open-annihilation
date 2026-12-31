// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaign book and its chapters: drawing the adventure screen and its
// lists, binding the book, choosing a row, starting a chapter or its battle
// briefing, and walking the campaigns.

#include "match_setup.hpp"

#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "runtime_calls.hpp"

#include <algorithm>
#include <optional>

namespace oa::kingdoms::app {

namespace runtime_calls {

void highlight_row(Frame& frame, int32_t x_start, int32_t width, const campaign::Widget& field) {
    // Both focus states use the list's gold brush.
    fill_brush(frame, x_start, field.y, width, field.height, {190, 175, 90, 100});
}

} // namespace runtime_calls

namespace {

/// Put each slider behind the buttons and captions that overlap it.
void draw_choice_lists(campaign::Widget& shown, Frame& frame, campaign::Widget& tracks) {
    using Kind = oa::formats::gui::Kind;
    for (auto& item : shown.children) {
        if (item.kind != Kind::list_box)
            continue;
        append_list_bar(item, tracks.children, nullptr);
        for (const auto& group : item.children) {
            if (group.kind != Kind::group_box || group.height <= 0)
                continue;
            if (item.selection < item.first_row || item.selection > item.last_row)
                continue;
            auto row = group;
            row.y += (item.selection - item.first_row) * group.height;
            highlight_row(frame, item.x, group.width, row);
        }
        item.children.clear();
    }
}

} // namespace

namespace runtime_calls {

bool compose_adventure(Runtime& runtime) {
    const auto& adventure = runtime.story->journal;
    if (adventure.screen == Screen::loading && runtime.story->loading_picture) {
        runtime.composed = *runtime.story->loading_picture;
        return true;
    }
    runtime.composed = *runtime.background_frame;
    auto& frame = *runtime.composed;
    auto draw = [&](const auto& root, bool background, MenuInput* menu = nullptr) {
        if (background)
            runtime.problem = draw_panel(*runtime.store, root, frame, runtime.pictures);
        if (runtime.problem.empty())
            runtime.problem =
                draw_controls(*runtime.store, root, frame, runtime.pictures, {}, menu).problem;
        return runtime.problem.empty();
    };
    if (adventure.screen == Screen::choice) {
        auto book = adventure.book;
        std::erase_if(book.children, [](const auto& child) { return !child.enabled; });
        for (auto& field : book.children)
            if (same_name(field.name.text, "HelpText"))
                ui::gui::panel::caption_existing(field, "");
        if (!draw(book, true))
            return false;
        draw_campaign_picture(runtime, book, frame);
        dim_frame(frame);
    } else if (adventure.screen == Screen::saves && !draw(adventure.book, true))
        return false;
    auto shown = runtime.panel_root;
    for (size_t index = 0; index < shown.children.size(); ++index) {
        auto& item = shown.children[index];
        item.state = runtime.menu->state(index);
        if (item.name.text == "HelpText" && item.state >= 0 &&
            static_cast<size_t>(item.state) < item.texts.size()) {
            auto help = runtime.menu->help_text();
            if (adventure.screen == Screen::choice) {
                const int x = runtime.menu->pointer_x(), y = runtime.menu->pointer_y();
                for (const auto& row : shown.children)
                    if (row.name.text == "IronPlague" && !row.enabled && x >= row.x && y >= row.y &&
                        int64_t(x) - row.x < row.width && int64_t(y) - row.y < row.height)
                        help = row.help.text.text;
            }
            if (adventure.screen == Screen::book && !runtime.story->notice.empty())
                help = runtime.story->notice;
            set_hover_text(item.texts[static_cast<size_t>(item.state)], help);
            fit_help_line(*runtime.store, frame, runtime.pictures, item);
        }
    }
    if (adventure.screen == Screen::choice) {
        runtime.problem = draw_panel(*runtime.store, shown, frame, runtime.pictures);
        if (!runtime.problem.empty())
            return false;
        campaign::Widget tracks;
        draw_choice_lists(shown, frame, tracks);
        if (!draw(tracks, false))
            return false;
    }
    const bool panel = adventure.screen != Screen::briefing && adventure.screen != Screen::choice;
    if (!draw(shown, panel, runtime.menu.get()))
        return false;
    if (adventure.screen == Screen::book)
        draw_campaign_picture(runtime, shown, frame);
    // Keep each slider, template and visible row under the list that owns it.
    auto children = [&](auto&& visit, const campaign::Widget& parent) -> bool {
        for (const auto& item : parent.children) {
            if (item.children.empty() || !item.enabled || item.close_byte)
                continue;
            if (!draw(item, false) || !visit(visit, item))
                return false;
        }
        return true;
    };
    if (!children(children, shown))
        return false;
    for (const auto& item : shown.children) {
        if (item.name.text != "IronPlague" || item.enabled)
            continue;
        const auto right = std::min<int64_t>(frame.width(), int64_t(item.x) + item.width);
        const auto bottom = std::min<int64_t>(frame.height(), int64_t(item.y) + item.height);
        for (int y = std::max(0, item.y); y < bottom; ++y) {
            for (int x = std::max(0, item.x); x < right; ++x) {
                auto& pixel = frame.pixels()[y * frame.stride() + x];
                const auto grey = static_cast<uint8_t>(
                    ((pixel & 31) + ((pixel >> 5) & 31) + ((pixel >> 10) & 31)) * 2
                );
                pixel = present::palette::pack_opaque(grey, grey, grey);
            }
        }
    }
    return true;
}

const char* campaign_chooser(const Runtime& runtime) {
    const bool several = runtime.story && runtime.story->books.size() > 1;
    const bool combined = runtime.store->file_size("guis/playercampaigndialogue.gui") != 0;
    const bool single = runtime.store->file_size("guis/playerdialogue.gui") != 0;
    return (several && combined) || !single ? "guis/playercampaigndialogue.gui"
                                            : "guis/playerdialogue.gui";
}

void bind_adventure(Runtime& runtime) {
    auto& state = runtime.story->journal;
    if (!state.problem.empty()) {
        if (!runtime.menu)
            runtime.menu = std::move(runtime.covered_menu);
        fail(runtime, state.problem);
        return;
    }
    const auto& previous = runtime.menu ? runtime.menu : runtime.covered_menu;
    const int x = previous->pointer_x();
    const int y = previous->pointer_y();
    // Turning a page or choosing a row makes the same panel anew under a resting pointer.
    const bool arrives =
        !runtime.menu || !same_name(runtime.panel_root.name.text, state.root.name.text);
    if (state.screen == Screen::menu) {
        close_panel(runtime);
        return;
    } else {
        if (state.screen == Screen::choice || state.screen == Screen::book)
            runtime.oa_screens->open_menu(
                state.screen == Screen::choice ? "playerdialogue" : "bod"
            );
        const bool same_choice = state.screen == Screen::choice && runtime.menu &&
                                 runtime.panel_root.name.text == state.root.name.text;
        const auto shared =
            std::min(runtime.panel_root.children.size(), state.root.children.size());
        runtime.panel_root = state.root;
        auto menu = std::make_unique<MenuInput>(
            runtime.panel_root, false, nullptr, runtime.sound.get(), true
        );
        // Rebuilding the visible rows must not restart the caret's blink or lose focus.
        if (same_choice) {
            for (size_t i = 0; i < shared; ++i) {
                auto* edit = menu->single_edit(i);
                if (!edit)
                    continue;
                if (auto* old = runtime.menu->single_edit(i)) {
                    edit->window.active = old->window.active;
                    edit->repeat_counter = old->repeat_counter;
                }
            }
        }
        runtime.menu = std::move(menu);
    }
    if (arrives)
        runtime.menu->arrive(x, y);
    else
        runtime.menu->handle({MenuEvent::Kind::move, x, y});
}

bool show_chapter(Runtime& runtime) {
    auto& story = *runtime.story;
    if (auto error = story.read_orders(*runtime.store); !error.empty()) {
        // A bad chapter leaves the book open for Change User or a different page.
        story.mission_path.clear();
        story.notice = std::move(error);
        runtime.pending.push_back(story.notice);
        for (auto& button : story.journal.book.children)
            if (button.name.text == "Play")
                button.enabled = button.state = 0;
        story.journal.root = story.journal.book;
        return true;
    }
    const auto page = story.journal.page();
    runtime.pending.emplace_back(
        story.book().title + ", chapter " + std::to_string(page) + ": " +
        story.book().titles.at(page - 1)
    );
    runtime.pending.push_back("Chapter " + std::string(story.journal.mission()));
    return true;
}

namespace {

/// Reads the sides and finds the one a mission is played as, from its first player.
/// @param[out] sides the installed sides
/// @return row in the table, empty when the mission or the sides cannot be read
std::optional<uint8_t> mission_side(
    const AssetStore& store, const std::string& mission_path, data::defs_sides::SideTable& sides
) {
    namespace tdf = oa::formats::tdf;
    const auto source = store.read_if_present(mission_path);
    tdf::OwnedDocument document;
    if (!source || !document.parse(
                       {reinterpret_cast<const char*>(source->bytes.data()), source->bytes.size()}
                   ))
        return {};
    const auto* header = tdf::find_child(document.root(), "GlobalHeader");
    const char* row = header ? tdf::find_value(header, "Player1") : nullptr;
    if (!row || !read_table(store, "gamedata/sidedata.tdf", sides, data::defs_sides::load_text))
        return {};
    // A player line that names no side is played as the first one.
    int8_t side = 0;
    (void)assign_declared_side(side, row, sides.sides, sides.count);
    if (side >= sides.count)
        return {};
    return static_cast<uint8_t>(side);
}

} // namespace

int32_t play_campaign_film(Runtime& runtime, const char* path) {
    auto& cinema = runtime.cinema;
    if (path == nullptr || *path == '\0')
        return 0;
    // A window closed during one film ends the ones after it.
    if (cinema.quit)
        return OA_KINGDOMS_MOVIE_INTERRUPTED;
    auto movies = cinema.screens(*runtime.store);
    movies.hooks.pause(movies.hooks.context, true);
    const int32_t result = movies.video_play_bink(path);
    movies.hooks.pause(movies.hooks.context, false);
    if (cinema.failure)
        std::rethrow_exception(cinema.failure);
    runtime.pending.push_back(
        std::string("Campaign movie ") + path +
        (result == OA_KINGDOMS_MOVIE_PLAYED        ? ": finished"
         : result == OA_KINGDOMS_MOVIE_INTERRUPTED ? ": skipped"
                                                   : ": not in this installation")
    );
    return result;
}

bool choose_row(
    Runtime& runtime, KingdomsListBox& list, std::string_view label, const MenuEvent& event
) {
    if (event.kind == MenuEvent::Kind::key) {
        // In the campaign chooser the name field owns both ends of the line.
        if (runtime.story && (event.key == menu_keys::home || event.key == menu_keys::end))
            return false;
        return runtime.menu->navigate_list(list, event, runtime.dragging);
    }
    int32_t selected = list.selection;
    if (event.kind == MenuEvent::Kind::wheel) {
        const auto& area = list.window;
        if (list.item_count < 2 || event.x < area.left || event.x >= area.left + area.width ||
            event.y < area.top || event.y >= area.top + area.height)
            return false;
        constexpr int32_t rows_per_notch = 1;
        selected = oa::ui::kit::wheel_offset(
            runtime.list_wheel, event.notches, rows_per_notch, selected, list.item_count - 1
        );
    }
    if (event.kind == MenuEvent::Kind::press) {
        int32_t row = list.first_visible;
        for (const auto& field : runtime.panel_root.children) {
            if (!same_name(field.name.text, label))
                continue;
            if (event.x >= list.window.left && event.x - list.window.left < list.window.width &&
                event.y >= field.y && event.y - field.y < field.height) {
                selected = row;
            }
            ++row;
        }
    }
    if (selected >= 0 && selected < list.item_count && selected != list.selection) {
        list.selection = selected;
        return true;
    }

    return false;
}

} // namespace runtime_calls

namespace {

/// Begins the chapter's loading phase, which plays its side's film and its own
/// in the order, and with the skip, of a replay from the result panel.
void play_chapter_films(Runtime& runtime) {
    namespace video = media::video;

    struct Launch {
        Runtime& runtime;
        uint8_t side{};
    } launch{runtime};

    auto sides = std::make_unique<data::defs_sides::SideTable>();
    // The load that follows reports a mission or a side table it cannot read.
    const auto side = mission_side(*runtime.store, runtime.story->mission_path, *sides);
    if (!side)
        return;
    launch.side = *side;
    auto game = std::make_unique<KingdomsGame>();
    data::defs_sides::store(game.get(), sides.get());
    video::CampaignMovieHooks movies{};
    movies.context = &launch;
    movies.mode = [](void* owner, oa_ref32) -> int32_t {
        return static_cast<Launch*>(owner)->runtime.story->mission.header.kind;
    };
    movies.side = [](void* owner, oa_ref32) { return static_cast<Launch*>(owner)->side; };
    movies.slot = [](void* owner, oa_ref32, int32_t slot) {
        return sim::scenario::mission_units::sim_mission_string(
            static_cast<Launch*>(owner)->runtime.story->mission, slot
        );
    };
    movies.play = [](void* owner, const char* path) {
        return play_campaign_film(static_cast<Launch*>(owner)->runtime, path);
    };
    constexpr int32_t loading_phase = 1;
    video::video_play_named_movie(*game, loading_phase, movies);
}

/// Ends a loaded chapter at tick 0 by opening its result panel. Proceed,
/// sent later through the menu, is what leaves that panel.
bool finish_walked_chapter(Runtime& runtime) {
    if (!runtime.battle || !arm_campaign_result(*runtime.battle, runtime.campaign_win))
        return fail(runtime, "The loaded chapter has no result screen."), false;
    const auto finish = take_battle_finish(*runtime.battle);
    std::ostringstream clock_line;
    clock_line << "Finish clock " << finish.game.finish_clock;
    runtime.pending.push_back(clock_line.str());
    begin_finish(runtime, finish);
    return true;
}

} // namespace

namespace runtime_calls {

bool start_chapter(
    Runtime& runtime,
    const char* saved,
    const std::vector<oa::data::mutators::ResolvedMutator>* mutators
) {
    auto& story = *runtime.story;
    const bool films_shown = std::exchange(story.films_shown, false);
    if (!story.journal.problem.empty()) {
        fail(runtime, story.journal.problem);
        return false;
    }
    if (!same_name(story.journal.launch_file(), story.mission.campaign_name)) {
        if (auto error = story.read_orders(*runtime.store); !error.empty()) {
            fail(runtime, std::move(error));
            return false;
        }
    }
    if (!runtime.match_ticks) {
        auto battle = begin_played_battle(runtime, runtime.saves != nullptr);
        if (saved) {
            const auto chapter = prepare_chapter_resume(*battle, story, *runtime.store, saved);
            if (!chapter) {
                refuse_save(runtime, damaged_save);
                return true;
            }
            const auto& saved_book = story.books.at(static_cast<size_t>(chapter->book));
            const auto& mission = saved_book.table.missions[chapter->page - 1];
            if (auto reason = show_campaign_pack(runtime, saved_book.file); !reason.empty()) {
                refuse_save(runtime, std::move(reason));
                return true;
            }
            if (auto reason = saved_battle_problem(
                    saved,
                    *runtime.store,
                    map_stem(mission.file),
                    true,
                    runtime.played_profile.get()
                );
                !reason.empty()) {
                std::ignore = show_campaign_pack(runtime, story.journal.file());
                refuse_save(runtime, std::move(reason));
                return true;
            }
            if (runtime.battle)
                release_battle(runtime);
            else
                take_menu_pointer(runtime);
            story.victory.reset();
            if (!same_name(saved_book.file, story.journal.file()) ||
                chapter->page != story.journal.page()) {
                story.journal.resume_page(saved_book.file, chapter->page);
                if (!story.journal.problem.empty()) {
                    fail(runtime, story.journal.problem);
                    return false;
                }
                if (!show_chapter(runtime))
                    return false;
            }
        }
        runtime.battle = std::move(battle);
    } else {
        play_latest_profile(runtime);
    }
    if (!films_shown)
        play_chapter_films(runtime);
    release_menu_pictures(runtime);
    story.loading_picture.reset();
    runtime.pending.emplace_back("LoadScreen");
    if (!saved)
        runtime.pending.push_back(story.printed_orders());
    std::string report;
    story.book_pointer.emplace(runtime.battle_x, runtime.battle_y);
    // A counted chapter never enters the live loop, which copies Smooth motion.
    prefs::Values stored;
    if (runtime.preferences_file)
        stored = prefs::load(*runtime.preferences_file);
    const auto played = settings::read_profile_settings(stored, {}).current;
    runtime.ground.smooth_motion = played.smooth_motion;
    runtime.ground.water_ripples = played.water_ripples;
    runtime.ground.coastal_waves = played.coastal_waves;
    runtime.ground.underwater_shimmer = played.underwater_shimmer;
    runtime.ground.naval_reflections = played.naval_reflections;
    const auto error = check_terrain(
        runtime.keyboard,
        *runtime.store,
        story.mission_path.substr(story.mission_path.find_last_of("/\\") + 1),
        !runtime.snapshot.empty() && runtime.match_ticks.has_value(),
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        &story,
        runtime.give_orders,
        &runtime.ground,
        runtime.battle.get(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        nullptr,
        runtime.options.language(),
        nullptr,
        runtime.played_profile.get(),
        mutators ? *mutators : runtime.launched_mutators(),
        runtime.mutators_folder,
        runtime.launch_mutators ? runtime.launch_mutators->none : runtime.no_mutators,
        {},
        {},
        {},
        {},
        nullptr,
        options::battle_visuals(runtime.options)
    );
    runtime.showing_battle = error.empty() && runtime.match_completed && runtime.match_ticks &&
                             !runtime.snapshot.empty();
    if (!error.empty() || !runtime.match_completed)
        runtime.battle.reset();
    // The battle opens by itself, under its aims.
    if (runtime.battle) {
        take_loading_input(runtime);
        runtime.showing_battle = true;
    }
    if (error.empty() && !runtime.showing_battle)
        story.loading_picture = runtime.frame;
    if (!error.empty())
        story.show_notice(error);
    if (saved && !runtime.match_completed)
        runtime.refused_save = error.empty() ? damaged_save : error;
    runtime.pending.push_back(error.empty() ? std::move(report) : error);
    if (error.empty() && story.victory)
        return return_from_battle(runtime);
    if (runtime.campaign_walk && error.empty() && runtime.match_completed && runtime.battle)
        return finish_walked_chapter(runtime);
    bind_adventure(runtime);
    return true;
}

bool type_campaign_name(Runtime& runtime, std::string_view text) {
    bool typed = false;
    for (const auto key : ui::gui::letter_keys(text)) {
        // An ASCII letter has come as its key.
        if (!ui::gui::is_letter_key(key))
            continue;
        MenuEvent letter;
        letter.kind = MenuEvent::Kind::key;
        letter.key = key;
        typed = adventure_input(runtime, letter) || typed;
    }
    return typed;
}

bool adventure_input(Runtime& runtime, const MenuEvent& event) {
    auto& state = runtime.story->journal;
    const auto before = state.screen;
    const auto mission = std::string(state.mission());
    const bool key = event.kind == MenuEvent::Kind::key;
    const bool escape = key && event.key == menu_keys::escape;
    using Event = MenuEvent::Kind;
    using Action = campaign::ListPointer::Action;
    const auto open_briefing = [&](bool information) {
        state.brief(
            information,
            [](void* context, const auto& label, std::string& text) {
                auto& game = *static_cast<Runtime*>(context);
                wrap_briefing(*game.store, *game.composed, game.pictures, label, text);
            },
            &runtime
        );
    };
    if ((key || event.kind == Event::key_up) &&
        (event.key == menu_keys::left_shift || event.key == menu_keys::right_shift)) {
        state.shift = key;
        return false;
    }
    if (before == Screen::loading &&
        (escape || (key && event.key == menu_keys::enter) || event.kind == Event::press))
        return return_from_battle(runtime);
    if (key && (before == Screen::book || before == Screen::choice))
        runtime.menu->sound_key(event.key);
    if (key && before == Screen::book) {
        state.key(event.key);
    } else if (escape) {
        state.back();
    } else if (
        key && event.key == menu_keys::f2 &&
        (before == Screen::loading || before == Screen::briefing)
    ) {
        open_briefing(before == Screen::briefing);
    } else if (key && event.key == menu_keys::enter && before == Screen::choice) {
        state.click("OK");
    } else if (
        key && event.key == menu_keys::enter &&
        (before == Screen::briefing || before == Screen::information)
    ) {
        state.back();
    } else if (key && (before == Screen::choice || before == Screen::information)) {
        const auto code = state.shift && event.key >= 'a' && event.key <= 'z'
                              ? event.key - ('a' - 'A')
                              : event.key;
        state.control = event.primary;
        state.key(code);
    } else {
        const bool pointer =
            event.kind == Event::move || event.kind == Event::press || event.kind == Event::release;
        const auto action = event.kind == Event::press     ? Action::press
                            : event.kind == Event::release ? Action::release
                                                           : Action::move;
        const bool consumed =
            pointer && (before == Screen::choice || before == Screen::information) &&
            state.lists.handle(state.root, state.choice, state.rows, action, event.x, event.y);
        if (consumed) {
            runtime.menu->handle({Event::move, event.x, event.y});
            if (!state.lists.sound.empty())
                play_menu_sound(runtime, state.lists.sound);
            if (!state.lists.row.empty()) {
                const std::string& name = state.lists.row;
                const auto now = runtime.now;
                constexpr uint32_t double_click_ms = 500;
                const bool twice =
                    runtime.last_row == name &&
                    (event.double_click || now - runtime.last_press < double_click_ms);
                runtime.last_row = twice ? "" : name;
                runtime.last_press = now;
                state.click(name, twice);
            }
        } else {
            if (before == Screen::information && event.kind == Event::press) {
                for (const auto& group : state.root.children)
                    for (const auto& item : group.children)
                        if (item.kind == oa::formats::gui::Kind::radio_button &&
                            item.name.text == "Briefing" && event.x >= item.x &&
                            event.y >= item.y && int64_t(event.x) - item.x < item.width &&
                            int64_t(event.y) - item.y < item.height) {
                            state.click(item.name.text);
                            bind_adventure(runtime);
                            return true;
                        }
            }
            const bool changed = runtime.menu->handle(event);
            if (before == Screen::choice && event.kind == Event::press)
                state.choice.press(runtime.menu->pointed_name());
            const auto clicked = runtime.menu->take_choice();
            if (clicked.empty())
                return changed || (before == Screen::choice && event.kind == Event::move);
            runtime.last_row.clear();
            if (before == Screen::book && clicked == "LoadGame" && !runtime.match_ticks) {
                open_chooser(runtime, clicked);
                return true;
            }
            state.click(clicked);
        }
    }
    if ((before == Screen::choice || before == Screen::book) && !state.problem.empty()) {
        auto message = std::exchange(state.problem, {});
        bind_adventure(runtime);
        return compose_menu(runtime) &&
               show_message(runtime, {"ok", std::move(message), runtime.options.language()});
    }
    if (before != state.screen || mission != state.mission()) {
        runtime.last_row.clear();
        if (state.screen == Screen::book) {
            if (before == Screen::choice && state.chooses_campaign() &&
                !state.choice.accepted.empty()) {
                runtime.options.set_text("GameOptions", "FavoriteUser", state.player());
                runtime.options.set_text("GameOptions", "FavoriteCampaign", state.file());
                save_game_options(runtime);
            }
            if (!show_chapter(runtime))
                return false;
        } else if (
            state.screen == Screen::loading && before != Screen::briefing &&
            before != Screen::information
        ) {
            take_menu_pointer(runtime);
            return start_chapter(runtime);
        } else if (state.screen == Screen::menu)
            runtime.pending.emplace_back("MainMenu");
        else
            runtime.pending.push_back(state.root.name.text);
    }
    bind_adventure(runtime);
    // The way back to the main menu has closed the book, and its journal with it.
    if (!runtime.story)
        return true;
    // Delete asks in the game's own box, over the names as they are now.
    if (state.screen == Screen::choice && !state.choice.confirmation.empty())
        return compose_menu(runtime) &&
               show_message(
                   runtime, {"yesno", state.choice.confirmation, runtime.options.language()}
               );
    return true;
}

} // namespace runtime_calls

namespace {

/// Presses Play the Adventure. The menu action opens the campaign chooser.
bool open_adventure(Runtime& runtime) {
    HitBox box{};
    if (!movie_hit_box("PlayStory", box))
        return false;
    MenuEvent event{};
    event.kind = MenuEvent::Kind::press;
    event.x = box.x;
    event.y = box.y;
    return take_menu_input(runtime, event);
}

/// Records the orders the briefing draws for the chapter now on the page.
void log_orders(Runtime& runtime) {
    std::string line("Orders ");
    line.append(runtime.story->printed_orders());
    runtime.pending.push_back(std::move(line));
}

} // namespace

namespace runtime_calls {

void log_screen(Runtime& runtime) {
    std::string line("OA screen ");
    line.append(runtime.oa_screens->screen_id());
    runtime.pending.push_back(std::move(line));
}

} // namespace runtime_calls

namespace {

/// Records the Iron Plague's last page so the book opens there.
void arm_final_chapter(Runtime& runtime) {
    if (!runtime.campaign_final || !runtime.story)
        return;
    const auto player = runtime.story->journal.choice.selected();
    if (player.empty())
        return;
    for (const auto& book : runtime.story->books) {
        if (!same_name(book.file, "the iron plague.tdf"))
            continue;
        runtime.progress[{player, "the iron plague.tdf"}] = static_cast<uint32_t>(book.table.count);
        return;
    }
}

/// Presses and releases Proceed. A chapter played again opens a new result
/// panel, which is success. The same panel still open is a missed press.
bool press_proceed(Runtime& runtime) {
    const auto* button = runtime.menu->battle_panel("Proceed", "Button");
    MenuEvent event{};
    event.x = button->left + button->width / 2;
    event.y = button->top + button->height / 2;
    std::ostringstream point;
    point << "Proceed at " << event.x << ' ' << event.y;
    runtime.pending.push_back(point.str());
    const auto opened = runtime.match_opens;
    event.kind = MenuEvent::Kind::press;
    (void)take_menu_input(runtime, event);
    if (!runtime.problem.empty())
        return false;
    if (runtime.match && runtime.match_opens == opened) {
        event.kind = MenuEvent::Kind::release;
        (void)take_menu_input(runtime, event);
        if (!runtime.problem.empty())
            return false;
    }
    if (runtime.match && runtime.match_opens == opened) {
        std::ostringstream missed;
        missed << "Proceed left the result panel open at " << event.x << ' ' << event.y << '.';
        return fail(runtime, missed.str()), false;
    }
    return true;
}

/// Opens one book and ends each loaded chapter at tick 0 through Proceed.
bool open_selected_book(Runtime& runtime, bool iron) {
    runtime.options.set_text(
        "GameOptions", "FavoriteCampaign", iron ? "The Iron Plague" : "Book of Darien"
    );
    runtime.pending.emplace_back(
        iron ? "Campaign walk The Iron Plague" : "Campaign walk Book of Darien"
    );
    if (!runtime.story) {
        if (!open_adventure(runtime))
            return false;
        if (!runtime.story)
            return false;
    }
    auto& journal = runtime.story->journal;
    // Play the Adventure leaves the chooser up until the favorite player is
    // accepted. Accept that player so the book is showing, then Change User
    // opens the dialogue. The book is recorded before the dialogue.
    if (journal.screen == Screen::choice) {
        journal.click(iron ? "IronPlague" : "BookOfDarien");
        if (iron)
            arm_final_chapter(runtime);
        journal.click("OK");
        bind_adventure(runtime);
        if (!runtime.problem.empty())
            return false;
    }
    // The second book is chosen from the campaign list, which the open book
    // reaches through Change User.
    if (journal.screen == Screen::book) {
        log_screen(runtime);
        journal.click("ChangeUser");
        bind_adventure(runtime);
    }
    if (journal.screen == Screen::choice) {
        log_screen(runtime);
        for (const auto& name : journal.choice.profiles)
            runtime.pending.emplace_back("Campaign profile " + name);
        journal.click(iron ? "IronPlague" : "BookOfDarien");
        bind_adventure(runtime);
        // OK submits the player selected, which is the favorite user.
        if (iron)
            arm_final_chapter(runtime);
        journal.click("OK");
        bind_adventure(runtime);
    }
    runtime.pending.emplace_back("Campaign player " + std::string(journal.player()));
    log_screen(runtime);
    if (!show_chapter(runtime))
        return false;
    log_orders(runtime);
    if (runtime.campaign_open_only)
        return true;
    const int limit = runtime.campaign_chapters;
    int played = 0;
    for (;;) {
        if (limit > 0 && played >= limit)
            break;
        const auto mission = std::string(journal.mission());
        runtime.campaign_win = !(runtime.campaign_defeat && limit > 0 && played + 1 == limit);
        if (!start_chapter(runtime))
            return false;
        if (!press_proceed(runtime))
            return false;
        if (!runtime.story)
            return true;
        log_orders(runtime);
        ++played;
        if (journal.mission() == mission)
            return true;
    }
    if (!iron && runtime.campaign_revisit) {
        while (journal.page() > 1) {
            const auto before = journal.page();
            journal.click("PreviousPage");
            if (journal.page() == before) {
                fail(runtime, "The book did not return to the first chapter.");
                return false;
            }
        }
        bind_adventure(runtime);
        if (!show_chapter(runtime))
            return false;
        log_orders(runtime);
        runtime.campaign_win = true;
        if (!start_chapter(runtime))
            return false;
        if (!press_proceed(runtime))
            return false;
    }
    return true;
}

} // namespace

namespace runtime_calls {

bool walk_campaigns(Runtime& runtime) {
    // Aaron sorts ahead of Walker, so the favorite user is the name OK submits.
    const auto players = campaign_players_folder(runtime);
    std::filesystem::create_directories(players / "Aaron");
    std::filesystem::create_directories(players / "Walker");
    runtime.options.set_text("GameOptions", "FavoriteUser", "Walker");
    if (runtime.campaign_iron)
        return open_selected_book(runtime, true);
    if (!open_selected_book(runtime, false))
        return false;
    if (runtime.campaign_open_only)
        return true;
    if (!runtime.story->journal.expansion_available()) {
        fail(runtime, "The Iron Plague is not available for the campaign walk.");
        // create returns before the frame loop, which is what usually prints these lines.
        write_pending(runtime);
        return false;
    }
    if (runtime.campaign_chapters)
        return true;
    return open_selected_book(runtime, true);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
