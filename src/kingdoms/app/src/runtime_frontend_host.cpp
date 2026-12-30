// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu as the frontend's host: opening it and the screens it calls,
// its films and choices, the dialogs it follows, the players' saves folder
// and the Atlas of Darien.

#include "runtime_calls.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/media/movie_keys.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

void open_darien_atlas(Runtime& runtime) {
    // The application's data folder, not the Open Annihilation folder. That
    // folder is Total Annihilation's files, and Kingdoms' copy is inside it.
    const bool named = runtime.launch != nullptr && runtime.launch->data_folder.has_value();
    const auto destination = oa::formats::atlas::pages_folder(
        named ? *runtime.launch->data_folder : oa::platform::preferences::data_directory()
    );
    std::vector<oa::formats::atlas::Replacement> replacements;
    for (auto& [name, file] : ui::language::replaced_files("atlas"))
        replacements.push_back({std::move(name), std::move(file)});
    const oa::formats::atlas::Prepared prepared =
        oa::formats::atlas::prepare(runtime.folder / "atlas", destination, replacements);
    if (!prepared.ok) {
        runtime.oa_screens->notice_now(
            "oa_box_atlas",
            "Atlas of Darien",
            prepared.problem.empty() ? "The Atlas could not be prepared." : prepared.problem
        );
        return;
    }
    const auto kind = oa::formats::atlas::open_kind(
        runtime.services.request.phone, oa::platform::running_in_steam_game_mode()
    );
    const std::string folder = oa::platform::path_to_utf8(destination);
    if (kind == oa::formats::atlas::OpenKind::game_mode_notice) {
        runtime.oa_screens->notice_now(
            "oa_box_atlas",
            "Atlas of Darien",
            "Steam's Game Mode has no browser for these pages. They are in " + folder + "."
        );
        return;
    }
    if (kind == oa::formats::atlas::OpenKind::web_view) {
        const oa::app::PlatformHooks& hooks = oa::app::platform_hooks();
        std::string why;
        const std::string index = oa::platform::path_to_utf8(prepared.index);
        if (hooks.show_html_page != nullptr &&
            hooks.show_html_page(hooks.context, index.c_str(), &why))
            return;
        runtime.oa_screens->notice_now(
            "oa_box_atlas",
            "Atlas of Darien",
            why.empty() ? "The Atlas pages are in " + folder + "." : why
        );
        return;
    }
    // The browser gets only the local index made for this install. A run
    // without a desktop keeps the request through the same link hooks.
    const auto& browser = runtime.web_links.opener;
    std::error_code error;
    if (browser.open && std::filesystem::is_regular_file(prepared.index, error) &&
        browser.open(browser.context, oa::app::file_uri(prepared.index).c_str()))
        return;
    runtime.oa_screens->notice_now(
        "oa_box_atlas",
        "Atlas of Darien",
        "The browser could not open the Atlas. The pages are in " + folder + "."
    );
}

bool open_main_menu(Runtime& runtime, bool earlier) {
    runtime.story.reset();
    drop_battle(runtime);
    runtime.covered_menu.reset();
    runtime.script.earlier_menu = earlier;
    runtime.destination = menu::Destination::none;
    const auto menu = runtime.store->read_if_present(
        runtime.script.earlier_menu ? "guis/mainmenu.gui"
                                    : oa::kingdoms::ui::shell::main_menu_resource
    );
    if (!menu) {
        fail(runtime, "This installation has no main menu screen.");
        return false;
    }
    const std::string_view text(
        reinterpret_cast<const char*>(menu->bytes.data()), menu->bytes.size()
    );
    const auto decoded = oa::formats::gui::parse(text);
    if (!decoded.ok()) {
        fail(runtime, "The main menu screen could not be read.");
        return false;
    }
    runtime.screen = oa::kingdoms::ui::shell::open_screen(*decoded.value);
    if (!runtime.screen.main_menu) {
        fail(runtime, "The screen that opened is not the main menu.");
        return false;
    }
    runtime.frame.emplace(runtime.screen.width, runtime.screen.height);
    runtime.root = decoded.value->roots.front();
    if (runtime.script.earlier_menu) {
        auto problem = draw_panel(*runtime.store, runtime.root, *runtime.frame, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
        runtime.background = std::string(kPictureFolder) +
                             runtime.root.frames[static_cast<size_t>(runtime.root.state)].gaf.text;
    } else if (!draw_background(runtime, runtime.root))
        return false;
    runtime.background_frame = *runtime.frame;
    auto drawn = draw_controls(
        *runtime.store, runtime.root, *runtime.frame, runtime.pictures, runtime.version
    );
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    runtime.options_installed = has_installed_options(runtime);
    runtime.hardware_cursor = runtime.options.flag(
        "RendererOptions", "UseHardwareCursor", platform::default_hardware_cursor
    );
    runtime.controls = std::move(drawn.lines);
    runtime.composed = *runtime.frame;
    // The intro plays once in a run, before the first adventure and not after a battle.
    const auto played = runtime.panels ? runtime.panels->played : 0;
    runtime.panels = std::make_unique<MenuPanels>(
        *runtime.store, runtime.options, runtime.services, runtime.sound.get()
    );
    runtime.panels->played = played;
    runtime.sound->prepare_menu();
    runtime.menu = std::make_unique<MenuInput>(
        runtime.root,
        runtime.demo ? runtime.store.get() : nullptr,
        runtime.panels.get(),
        runtime.sound.get()
    );
    if (runtime.options_installed)
        runtime.menu->enable_options();
    runtime.oa_screens->open_menu(runtime.script.earlier_menu ? "mainmenu" : "mainmenu1");
    update_battle_size(runtime);
    if (!runtime.demo) {
        const auto& request = runtime.services.request;
        runtime.hover.open(*runtime.store, runtime.root);
        auto& details = runtime.oa_screens->details;
        details.folder = oa::platform::path_to_utf8(runtime.folder);
        details.other =
            request.ta_folder ? oa::platform::path_to_utf8(*request.ta_folder) : std::string{};
        details.expansion = inspect_kingdoms_install(runtime.folder).iron_plague;
        installation_notices(runtime, request.found_from);
    }
    // The expansion notice above owns the menu when it is already open.
    if (!runtime.oa_screens->modal())
        maybe_iron_plague_notice(runtime);
    offer_mutator_crash(runtime);
    if (runtime.oa_screens->modal()) {
        if (!compose_menu(runtime))
            return false;
    } else
        runtime.oa_screens->draw(*runtime.composed);
    return draw_pointer(runtime);
}

void bind_caller(Runtime& runtime) {
    auto& root = *runtime.caller;
    if (auto* label = ui::gui::panel::find_deep(root, "MapName")) {
        for (auto& face : label->texts)
            face.text = {static_cast<int32_t>(runtime.network_map.size()), runtime.network_map};
    }
    if (auto* label = ui::gui::panel::find_deep(root, "BookName")) {
        for (auto& face : label->texts)
            face.text = {
                static_cast<int32_t>(runtime.player_profiles.current.size()),
                runtime.player_profiles.current
            };
    }
    runtime.menu =
        std::make_unique<MenuInput>(root, nullptr, nullptr, runtime.sound.get(), false, true);
}

} // namespace runtime_calls

namespace {

/// Retains the caller's direct controls and the visible rows and slider faces.
/// A list's row template is not a visible child.
void append_caller(std::vector<formats::gui::Widget>& controls, formats::gui::Widget& item) {
    using formats::gui::Kind;
    if (!item.enabled)
        return;
    auto nested = std::move(item.children);
    const auto kind = item.kind;
    if (kind != Kind::group_box)
        controls.push_back(std::move(item));
    for (auto& child : nested)
        if (kind != Kind::list_box || child.kind == Kind::slider)
            append_caller(controls, child);
}

} // namespace

namespace runtime_calls {

bool open_caller(Runtime& runtime, std::string_view name, bool viewer) {
    auto& root = runtime.caller.emplace();
    if (!setup::load_screen(*runtime.store, name, root)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    if (name == "battlemenumulti") {
        if (!setup::Room::paint_map_caller(
                *runtime.store, root, runtime.player_profiles.current, viewer
            )) {
            fail(runtime, "Could not prepare the network battle room.");
            return false;
        }
        std::vector<formats::gui::Widget> visible;
        for (auto& child : root.children)
            append_caller(visible, child);
        root.children = std::move(visible);
    } else {
        ui::gui::panel::word_captions(root, data::languages::pack_wording);
    }
    for (auto& child : root.children) {
        if (child.name.text == "HelpText")
            child.texts.clear();
        if (child.name.text == "Play") {
            child.enabled = false;
            child.state = ui::gui::toolkit_ops::face::disabled;
        }
        if (child.name.text == "Map" || child.name.text == "ViewMap") {
            child.enabled = (child.name.text == "ViewMap") == viewer;
            if (!child.enabled)
                child.frames.clear();
        }
        child.hittable = child.enabled && child.kind == formats::gui::Kind::button;
    }
    bind_caller(runtime);
    runtime.pending.push_back("Opened " + std::string(name) + ".");
    return compose_menu(runtime);
}

std::filesystem::path
unnamed_user_folder(const std::optional<std::filesystem::path>& preferences_file) {
    return preferences_file ? oa::app::user_folder_beside(*preferences_file)
                            : oa::platform::preferences::default_user_folder();
}

std::filesystem::path player_saves_folder(const Runtime& runtime, std::string_view game_id) {
    const std::filesystem::path saves{std::string(oa::platform::application().saves_folder)};
    if (runtime.launch != nullptr && runtime.launch->user_folder &&
        !runtime.launch->user_folder->empty())
        return *runtime.launch->user_folder / saves;
    const auto files =
        unnamed_user_folder(runtime.launch ? runtime.launch->preferences_file : std::nullopt);
    return files / std::string(game_id) / saves;
}

std::filesystem::path campaign_players_folder(const Runtime& runtime) {
    if (!runtime.profiles.empty())
        return runtime.profiles / "SavedGames";
    const auto& game = oa::platform::kingdoms();
    // The demo counts its saves in its own folder (demo.cpp), so `--user-folder` moves only
    // the full game's.
    return runtime.demo ? oa::platform::preferences::default_user_folder() / game.demo_bundle_id /
                              oa::platform::application().saves_folder
                        : player_saves_folder(runtime, game.id);
}

} // namespace runtime_calls

namespace {

/// A name or an answer typed with the click. Escape still skips the film.
bool typed_for_the_next_screen(const MenuEvent& event) {
    if (event.kind != MenuEvent::Kind::key || event.system)
        return false;
    return event.key != menu_keys::escape &&
           oa::media::types_a_character(static_cast<uint32_t>(event.key), event.num_lock);
}

} // namespace

namespace runtime_calls {

bool play_menu_film(Runtime& runtime, const menu::Selection& choice) {
    if (choice.movie.empty())
        return true;
    runtime.hover.reset();
    // The film stops on Escape. Letters and Enter belong to the screen it opens.
    std::deque<MenuEvent> typed;
    std::deque<MenuEvent> during;
    for (const auto& event : runtime.cinema.input) {
        if (typed_for_the_next_screen(event))
            typed.push_back(event);
        else
            during.push_back(event);
    }
    runtime.cinema.input = std::move(during);
    auto movies = runtime.cinema.screens(*runtime.store);
    (void)movies.video_play_bink(choice.movie);
    if (!typed.empty()) {
        typed.insert(typed.end(), runtime.cinema.input.begin(), runtime.cinema.input.end());
        runtime.cinema.input = std::move(typed);
    }
    if (runtime.panels)
        runtime.panels->finish_movie();
    if (runtime.cinema.failure)
        std::rethrow_exception(runtime.cinema.failure);
    if (runtime.cinema.quit)
        return false;
    runtime.pending.push_back(
        runtime.cinema.film.empty() ? "Cannot play " + std::string(choice.movie)
                                    : runtime.cinema.film + " finished."
    );
    return true;
}

bool open_choice(Runtime& runtime, const menu::Selection& choice) {
    auto& panels = *runtime.panels;
    if (!choice.panel.empty()) {
        if (!panels.problem.empty()) {
            fail(runtime, panels.problem);
            return false;
        }
        if (!panels.root) {
            runtime.pending.push_back("Missing screen " + std::string(choice.panel));
        } else {
            runtime.pending.push_back("Opened " + std::string(choice.panel));
            if (choice.destination == menu::Destination::machine)
                return open_setup(runtime, kSkirmishScreen);
            if (choice.destination == menu::Destination::opponent)
                return open_panel(runtime, "selectgame", Destination::pause, &*panels.root);
            runtime.destination = choice.destination;
        }
    }
    if (!choice.movie.empty()) {
        runtime.hover.reset();
        auto& cinema = runtime.cinema;
        auto movies = cinema.screens(*runtime.store);
        const bool credits = choice.movie == media::video::credits_movie;
        // The menu session paused its own stream before handing us the film.
        (void)movies.video_play_bink(choice.movie);
        panels.finish_movie();
        if (cinema.failure)
            std::rethrow_exception(cinema.failure);
        if (cinema.quit)
            return false;
        if (credits) {
            runtime.pending.emplace_back(
                cinema.film.empty()
                    ? "Credits could not be displayed."
                    : cinema.film + " finished. " +
                          (runtime.script.earlier_menu ? "MainMenu.gui" : "MainMenu1.gui")
            );
            return true;
        }
        runtime.pending.push_back(
            cinema.film.empty() ? "Cannot play " + std::string(choice.movie)
                                : cinema.film + " finished."
        );
    }
    if (runtime.destination == menu::Destination::none)
        return false;
    enter_panel(runtime);
    return true;
}

const char* battle_parent(const Runtime& runtime) {
    if (runtime.in_room)
        return room_panel(runtime);
    return runtime.story ? "bod" : kSkirmishScreen;
}

bool follow_dialog(Runtime& runtime, std::string_view button) {
    if (runtime.playback_menu) {
        if (button == "Exit")
            return stop_watching(runtime);
        if (button == "Options" && has_installed_options(runtime)) {
            open_installed_options(runtime);
            return true;
        }
        if (button == "Diplomacy" || button == "Control")
            return false;
    }
    if (runtime.paused && !runtime.binding && !runtime.playback_menu) {
        // The native desktop still owns both dialogs and the original click.
        if (button != "Yes" && button != "No")
            return false;
        auto paused = std::move(runtime.paused);
        paused->restore(runtime);
        const MenuEvent answer{
            button == "Yes" ? MenuEvent::Kind::accept_exit : MenuEvent::Kind::decline_exit
        };
        if (battle_input(*runtime.battle, answer, runtime.pending) == BattleAction::quit) {
            release_battle(runtime);
            runtime.pending.emplace_back("Exit confirmed: the game ends.");
            runtime.dialog = Destination::quit;
        } else {
            runtime.dialog = Destination::exit;
            runtime.oa_screens->open_menu(menus::resource(runtime.pause_mode, runtime.dialog));
        }
        return true;
    }
    const auto next = runtime.binding ? runtime.binding->activate(runtime.dialog, button)
                                      : menus::preview(runtime.pause_mode, runtime.dialog, button);
    if (next == runtime.dialog)
        return false;
    if (next == Destination::resume && runtime.paused) {
        if (runtime.playback_menu) {
            runtime.playback_menu = false;
            runtime.covered_menu.reset();
        }
        auto paused = std::move(runtime.paused);
        paused->restore(runtime);
        runtime.binding.reset();
        runtime.oa_screens->open_menu(battle_parent(runtime));
        return true;
    }
    switch (next) {
    case Destination::quit:
        runtime.pending.emplace_back("Exit confirmed: the game ends.");
        runtime.dialog = next;
        break;
    case Destination::restart:
        if (!runtime.binding)
            runtime.pending.emplace_back(
                "Restart requested. The preview has no battle to restart."
            );
        [[fallthrough]];
    case Destination::main_menu:
    case Destination::resume:
        // The match and the frontend now own the next frame.
        if (runtime.binding)
            runtime.dialog = next;
        else
            close_panel(runtime);
        break;
    default:
        if (runtime.playback_menu && next == Destination::pause)
            return open_playback_menu(runtime);
        return open_panel(runtime, menus::resource(runtime.pause_mode, next), next);
    }
    return true;
}

void main_menu(Runtime& runtime) {
    runtime.in_setup = false;
    runtime.covered_menu.reset();
    runtime.skirmish.reset();
    runtime.behind_dialog.reset();
    runtime.caller.reset();
    runtime.oa_screens->open_menu(runtime.script.earlier_menu ? "mainmenu" : "mainmenu1");
    // A battle that has just ended may have left no menu.
    const int32_t x = runtime.menu ? runtime.menu->pointer_x() : 0;
    const int32_t y = runtime.menu ? runtime.menu->pointer_y() : 0;
    runtime.menu = std::make_unique<MenuInput>(
        runtime.root, nullptr, runtime.panels.get(), runtime.sound.get()
    );
    if (runtime.options_installed)
        runtime.menu->enable_options();
    runtime.menu->arrive(x, y);
    runtime.pending.emplace_back("Returned to the main menu.");
}

void leave_to_main_menu(Runtime& runtime) {
    if (runtime.skirmish)
        main_menu(runtime);
    else
        close_panel(runtime);
}

bool double_click(Runtime& runtime, const MenuEvent& event, size_t child) {
    const auto row = runtime.skirmish->list_row(child, event.x, event.y);
    if (row < 0) {
        runtime.last_list.reset();
        return false;
    }
    constexpr size_t double_frames = 30;
    constexpr int tolerance = 4;
    const bool nearby = runtime.headless &&
                        runtime.frames_drawn - runtime.setup_press <= double_frames &&
                        std::abs(int64_t{event.x} - runtime.last_x) <= tolerance &&
                        std::abs(int64_t{event.y} - runtime.last_y) <= tolerance;
    const bool twice =
        runtime.last_list == child && runtime.setup_row == row && (event.double_click || nearby);
    runtime.setup_row = row;
    runtime.setup_press = runtime.frames_drawn;
    runtime.last_x = event.x;
    runtime.last_y = event.y;
    runtime.last_list = child;
    if (twice)
        runtime.last_list.reset();
    return twice;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
