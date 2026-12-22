// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/settings.hpp"

#include "settings_dialog.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/engine_settings/menu_places.hpp"
#include "oa/ui/kit/input.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::ui::settings {
using oa::data::languages::interface_text;

namespace {
KingdomsLanguageHooks g_language_hooks{};
KingdomsModChoices g_mod_choices{};
} // namespace

void set_kingdoms_language_hooks(KingdomsLanguageHooks hooks) {
    g_language_hooks = hooks;
}

KingdomsLanguageHooks kingdoms_language_hooks() {
    return g_language_hooks;
}

void set_kingdoms_mod_choices(KingdomsModChoices choices) {
    if (choices.ids.size() != choices.names.size())
        choices = {};
    else if (choices.ids.size() != choices.details.size())
        choices = {};
    else if (choices.ids.size() != choices.folders.size())
        choices = {};
    g_mod_choices = choices;
}

KingdomsModChoices kingdoms_mod_choices() {
    return g_mod_choices;
}

namespace {

kit::ToneSet tone_of(GameShown game) noexcept {
    if (game == GameShown::kingdoms)
        return kit::ToneSet::kingdoms;
    return kit::ToneSet::total_annihilation;
}

SwitchHooks hooks;

void add_control(Screen& screen, const Control& control) {
    screen.controls.at(static_cast<std::size_t>(screen.control_count++)) = control;
}

void add_mark(
    Screen& screen, const char* id, int x, int y, int drawn, const char* label, Action action
) {
    const int size = std::max(minimum_target, drawn);
    const int inset = (size - drawn) / 2;
    Control control;
    control.id = id;
    control.x = x - inset;
    control.y = y - inset;
    control.width = size;
    control.height = size;
    control.drawn_width = drawn;
    control.drawn_height = drawn;
    control.label_key = label;
    control.action = action;
    add_control(screen, control);
}

GameShown other_game(GameShown game) noexcept {
    return game == GameShown::totala ? GameShown::kingdoms : GameShown::totala;
}

/// Tells whether a menu is one of the pause menus, the playback menu of a
/// recording among them. All four are drawn on the same installed panel.
bool f2_menu(std::string_view menu) noexcept {
    return menu == "f2menusingleplayer" || menu == "f2menuskirmish" ||
           menu == "f2menumultiplayer" || menu == "oa_f2menu_replay";
}

/// Returns where a pause menu's Settings button sits: as far in from the
/// installed panel's left edge as Resume is from its right one, and level
/// with Resume.
constexpr kit::Point across_from_resume() noexcept {
    constexpr kit::Rect panel{31, 50, 486, 199};
    constexpr kit::Rect resume{436, 186, 37, 52};
    constexpr int side = engine_settings::menu_button_side;
    constexpr int mirrored = panel.x + (panel.x + panel.width) - (resume.x + resume.width);
    return {
        mirrored + (resume.width - side) / 2,
        resume.y + (resume.height - side) / 2,
    };
}

/// Tells whether the native library check asked for the Library's tab lines.
///
/// @return true when OA_NOTE_LIBRARY is set, non-empty and not 0
bool library_notes_requested() {
    const auto value = oa::platform::environment_value("OA_NOTE_LIBRARY");
    return value.has_value() && !value->empty() && value->front() != '0';
}

/// Writes the Library's package tabs once the Mods or Maps tab is on the screen.
///
/// The native library check asks for these lines. A shipped run does not.
///
/// @param list the screen's controls
/// @param model the Library
void note_library_tabs(const kit::DisplayList& list, const library::Library& model) {
    if (!library_notes_requested())
        return;
    bool packages = false;
    for (const kit::Control& control : list.controls)
        packages =
            packages || control.name == "library.tab.mods" || control.name == "library.tab.maps";
    if (!packages)
        return;
    std::string tabs;
    for (const kit::Control& control : list.controls) {
        if (!control.name.starts_with("library.tab."))
            continue;
        if (!tabs.empty())
            tabs.push_back(' ');
        tabs += control.name;
    }
    std::cout << "Library " << tabs << '\n';
    std::string mods;
    for (const library::Installed& row : model.inputs.installed) {
        if (row.kind != library::Kind::mod)
            continue;
        if (!mods.empty())
            mods.push_back(' ');
        mods += row.key;
    }
    std::string maps;
    for (const library::InstalledMaps& pack : model.inputs.map_packs) {
        if (pack.key.empty())
            continue;
        if (!maps.empty())
            maps.push_back(' ');
        maps += pack.key;
    }
    std::cout << "Library mods " << mods << '\n';
    std::cout << "Library maps " << maps << '\n';
}

/// Writes where an open dialog and its controls lie, in the window's pixels,
/// what each control shows, the parts of one that take a press of their own,
/// and every line of text.
///
/// The native window check presses and measures them there. A shipped run
/// writes nothing.
///
/// @param name the dialog's screen
/// @param canvas what it is laid out on
/// @param place its place there
/// @param list its controls, in its own points
void note_dialog_place(
    std::string_view name,
    const kit::Viewport& canvas,
    const kit::Rect& place,
    const kit::DisplayList& list
) {
    if (!library_notes_requested())
        return;
    std::cout << "Dialog " << name << ' ' << canvas.width << 'x' << canvas.height << " scale "
              << canvas.scale_percent << " at " << place.x << ' ' << place.y << ' ' << place.width
              << ' ' << place.height << '\n';
    for (const kit::Control& control : list.controls) {
        const kit::Rect at = kit::to_canvas(control.rect, canvas.scale_percent);
        std::cout << "Dialog control " << control.name << ' ' << place.x + at.x << ' '
                  << place.y + at.y << ' ' << at.width << ' ' << at.height << '\n';
        if (!control.text.empty())
            std::cout << "Dialog value " << control.name << ' ' << control.text << '\n';
    }
    for (const kit::AutomationEntry& entry : kit::automation_parts(list, {})) {
        if (!entry.part || !entry.shown)
            continue;
        const kit::Rect at = kit::to_canvas(entry.rect, canvas.scale_percent);
        std::cout << "Dialog control " << entry.name << ' ' << place.x + at.x << ' '
                  << place.y + at.y << ' ' << at.width << ' ' << at.height << '\n';
    }
    for (const kit::Item& item : list.items) {
        if (!item.text.empty())
            std::cout << "Dialog line " << item.text << '\n';
        for (const std::string& line : item.lines)
            if (!line.empty())
                std::cout << "Dialog line " << line << '\n';
        if (const auto* row = std::get_if<kit::RowFrame>(&item.look))
            for (const std::string& hint : row->hint_texts)
                std::cout << "Dialog line " << hint << '\n';
    }
}

} // namespace

void set_switch_hooks(const SwitchHooks& value) noexcept {
    hooks = value;
}

void bind_game_options(GameOptions options) {
    if (hooks.bind_options && options.read && options.write) {
        hooks.bind_options(hooks.context, options);
        hooks.game_controls = true;
    }
}

WindowChoice window_choice() {
    return {
        hooks.viewport,
        active_settings(hooks, hooks.request.profile).screen_size,
        hooks.remember_window
    };
}

void choose_screen_size(engine_settings::ScreenSize size) {
    if (hooks.accept_settings == nullptr)
        return;
    auto chosen = active_settings(hooks, hooks.request.profile);
    chosen.screen_size = size;
    hooks.accept_settings(hooks.context, chosen, false);
}

OpenRequest current_request() noexcept {
    return hooks.request;
}

engine_settings::EngineSettings current_settings(const engine_settings::Inputs& inputs) {
    return active_settings(hooks, hooks.request.profile, inputs);
}

SwitchRefusal OpenRequest::may_switch(GameShown target) const noexcept {
    if (during_match)
        return SwitchRefusal::during_match;
    if (command_line_chose)
        return SwitchRefusal::command_line;
    if (playing == target)
        return SwitchRefusal::already_there;
    if (!both_installed)
        return SwitchRefusal::missing_install;
    return SwitchRefusal::none;
}

bool Discovery::start_kingdoms() const noexcept {
    return interactive && !forced && !remembered && !explicit_folder && !has_ta && found_kingdoms;
}

library::Games current_games() {
    library::Games games;
    if (hooks.read)
        games = hooks.read(hooks.context);
    else {
        const bool ta = hooks.request.playing == GameShown::totala;
        games.rows[0].playing = ta;
        games.rows[2].playing = !ta;
        games.rows[0].installed = ta || hooks.request.both_installed;
        games.rows[2].installed = !ta || hooks.request.both_installed;
    }
    games.command_line_chose = hooks.request.command_line_chose;
    return games;
}

bool press_game(library::GameSlot game, bool in_match, const library::Games& games) {
    if (!hooks.press || in_match || hooks.request.during_match || hooks.request.command_line_chose)
        return false;
    const auto& row = games.rows.at(static_cast<size_t>(game));
    if (row.playing || (!row.installing &&
                        std::any_of(games.rows.begin(), games.rows.end(), [](const auto& other) {
                            return other.installing;
                        })))
        return false;
    return hooks.press(hooks.context, game);
}

Screen open_menu(const char* menu, const OpenRequest& request) {
    const bool kingdoms_menu = std::string_view(menu) != "oa_ta_main_menu";
    const auto shown = kingdoms_menu ? GameShown::kingdoms : GameShown::totala;
    const kit::ToneSet tone = tone_of(shown);
    kit::set_active_tone_set(tone);
    Screen screen;
    screen.id = menu;
    screen.tone = tone;
    const bool pause_menu = f2_menu(menu);
    if (pause_menu) {
        const kit::Point at = across_from_resume();
        add_mark(
            screen,
            "settings",
            at.x,
            at.y,
            engine_settings::menu_button_side,
            "Open Annihilation settings",
            Action::open_settings
        );
        return screen;
    }
    if (kingdoms_menu && std::string_view(menu) != "mainmenu" &&
        std::string_view(menu) != "mainmenu1")
        return screen;
    auto state = request;
    state.playing = shown;
    const bool offer_switch = state.may_switch(other_game(shown)) == SwitchRefusal::none;
    screen.exit_caption = "Exit to the system";
    if (kingdoms_menu) {
        screen.kingdoms_main_menu = true;
        // The menu's own Options button stands in the bottom right corner.
        constexpr auto places = engine_settings::menu_places(true, false);
        constexpr int side = engine_settings::menu_button_side;
        constexpr auto game = places.game_switch;
        if (offer_switch)
            add_mark(
                screen,
                "game-switch",
                game.x,
                game.y,
                side,
                "Total Annihilation",
                Action::confirm_switch
            );
        add_mark(
            screen,
            "library",
            places.library.x,
            places.library.y,
            side,
            "Library",
            Action::open_library
        );
        add_mark(
            screen,
            "settings",
            places.settings.x,
            places.settings.y,
            side,
            "Settings",
            Action::open_settings
        );
        return screen;
    }
    if (offer_switch)
        add_mark(screen, "game-switch", 12, 384, 32, "Games", Action::open_library);
    add_mark(screen, "library", 596, 384, 32, "Library", Action::open_library);
    return screen;
}

Action press_touch(Screen& screen, int x, int y) {
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[index];
        const bool inside = x >= control.x && y >= control.y && x < control.x + control.width &&
                            y < control.y + control.height;
        if (!inside)
            continue;
        screen.focus = index;
        return control.action;
    }
    return Action::none;
}

Overlay::Overlay() = default;
Overlay::~Overlay() = default;

void Overlay::open_menu(const char* name, kit::Point size, kit::Point shift) {
    viewport_ = hooks.viewport.x && hooks.viewport.y ? hooks.viewport : size;
    request_ = current_request();
    const std::string_view panel(name);
    // A match already in progress keeps the game links hidden on the main menu too.
    request_.during_match = request_.during_match || f2_menu(panel) ||
                            panel == "singleplayerexitmenu" || panel == "multiplayerexitmenu";
    if (hooks.settings || request_.profile)
        display_ = display_choices(active_settings(hooks, request_.profile));
    switching_ = false;
    folder_request_ = false;
    atlas_request_ = false;
    key_bindings_request_ = false;
    other_folder_ = false;
    folder_name_ = {};
    menu_ = settings::open_menu(name, request_);
    for (int i = 0; i < menu_.control_count; ++i) {
        menu_.controls[i].x += shift.x;
        menu_.controls[i].y += shift.y;
    }
    menu_.focus = -1;
    if (menu_.kingdoms_main_menu && hooks.read_packages)
        count_packages(read_library());
    show_menu();
    if (!fonts_)
        fonts_ = oa::platform::text_font::FontStack::open(
            oa::platform::text_font::bundled_font_directory()
        );
}

void Overlay::place_in(const kit::Viewport& window) {
    if (window.width <= 0 || window.height <= 0)
        return;
    const auto same = [&](const kit::Viewport& now) {
        return now.width == window.width && now.height == window.height &&
               now.density == window.density && now.safe.left == window.safe.left &&
               now.safe.top == window.safe.top && now.safe.right == window.safe.right &&
               now.safe.bottom == window.safe.bottom;
    };
    if (window_ && same(*window_))
        return;
    window_ = window;
    lay_out_dialog();
}

void Overlay::measure() {
    kit::Viewport canvas;
    canvas.width = viewport_.x;
    canvas.height = viewport_.y;
    canvas_ = kit::layer_viewport(
        window_.value_or(canvas),
        settings_open_ ? settings_->interface_percent() : display_.interface_percent
    );
    room_ = kit::frame_of(canvas_);
}

void Overlay::centre(kit::Point size) {
    place_ = kit::to_canvas({0, 0, size.x, size.y}, canvas_.scale_percent);
    const auto& safe = canvas_.safe;
    place_.x = safe.left + (canvas_.width - safe.left - safe.right - place_.width) / 2;
    place_.y = safe.top + (canvas_.height - safe.top - safe.bottom - place_.height) / 2;
    ++revision_;
    note_dialog_place(screen_.id, canvas_, place_, list_);
}

void Overlay::lay_out_dialog() {
    if (settings_open_)
        place_settings();
    else if (question_)
        place_prompt();
    else if (iron_notice_)
        place_iron_notice();
    else if (model_)
        layout();
}

void Overlay::place_settings() {
    measure();
    const auto size = settings_->resize(room_.size_class);
    list_ = settings_->layout();
    centre(size);
}

kit::Point Overlay::dialog_point(int x, int y) const noexcept {
    return kit::to_points({x - place_.x, y - place_.y}, canvas_.scale_percent);
}

void Overlay::count_packages(const library::Inputs& inputs) {
    menu_.library_mark = {};
    if (!hooks.read_packages)
        return;
    menu_.library_mark.corner = kit::OaButtonCorner::count;
    menu_.library_mark.count = library::added_package_count(inputs);
}

void Overlay::show_menu() {
    // The Library may have installed or removed a package.
    if (model_)
        count_packages(model_->inputs);
    model_.reset();
    settings_open_ = false;
    question_.reset();
    iron_notice_.reset();
    notice_ = false;
    library_prompt_ = false;
    pending_uninstall_.reset();
    list_ = {};
    screen_ = menu_;
    if (!screen_.kingdoms_main_menu)
        return;
    for (int i = 0; i < screen_.control_count; ++i) {
        const auto& mark = screen_.controls[i];
        kit::Control button;
        button.id = i;
        button.kind = kit::ControlKind::button;
        button.rect = {mark.x, mark.y, mark.width, mark.height};
        button.name = mark.id;
        button.text = interface_text(mark.label_key);
        if (mark.action == Action::confirm_switch)
            button.label = interface_text("Play Total Annihilation");
        else if (mark.action == Action::open_settings)
            button.label = interface_text("Open Annihilation settings");
        else
            button.label = button.text + " / " + std::string(interface_text("Games"));
        list_.tab_order.push_back(i);
        list_.controls.push_back(std::move(button));
    }
}

std::string Overlay::help_text(const std::string& fallback) const {
    if (request_.during_match && !modal() && screen_.focus >= 0)
        return std::string(interface_text(screen_.controls[screen_.focus].label_key));
    if (!screen_.kingdoms_main_menu || screen_.focus < 0)
        return fallback;
    const auto index = static_cast<size_t>(screen_.focus);
    const auto& control = list_.controls.at(index);
    return screen_.controls[index].action == Action::open_library ? control.text : control.label;
}

const engine_settings::EngineSettings* Overlay::take_game_settings() noexcept {
    return settings_ ? settings_->take_game_settings() : nullptr;
}

bool Overlay::refresh_settings(bool close) {
    using Dialog = SettingsDialog;
    const auto command = settings_->take_command();
    if (command == Dialog::library || command == Dialog::play) {
        show_menu();
        if (command == Dialog::play)
            return handle(Action::confirm_switch);
        (void)handle(Action::open_library);
        // Without the packages the Library has its Games section alone.
        if (!model_->inputs.games.only_section) {
            library::set_tab(*model_, settings_->library_tab());
            layout();
        }
        return true;
    }
    if (command == Dialog::change || command == Dialog::change_ta) {
        const bool kingdoms = command == Dialog::change;
        if (hooks.choose_folder && !request_.during_match && !request_.command_line_chose) {
            std::string problem;
            const auto game = kingdoms ? GameShown::kingdoms : GameShown::totala;
            auto selected = hooks.choose_folder(hooks.context, game, problem);
            if (!selected.empty()) {
                if (kingdoms) {
                    switching_ = true;
                } else {
                    details.other = std::move(selected);
                    hooks.request.both_installed = true;
                    open_menu(menu_.id, viewport_);
                }
                return true;
            }
            if (!problem.empty()) {
                notice("oa_box_folder_error", "Cannot use this folder", std::move(problem));
                return true;
            }
        }
    } else if (command == Dialog::language_changed) {
        language_changed_ = true;
    } else if (command == Dialog::key_bindings) {
        // Close Settings first. The page takes the next key, and this must not
        // fall through into a folder request.
        key_bindings_request_ = true;
        show_menu();
        return true;
    } else if (command == Dialog::atlas) {
        atlas_request_ = true;
    } else if (command != Dialog::none) {
        folder_request_ = true;
        other_folder_ = command == Dialog::other;
        switch (command) {
        case Dialog::mods:
            folder_name_ = "Mods";
            break;
        case Dialog::saves:
            folder_name_ = "Saves";
            break;
        case Dialog::screenshots:
            folder_name_ = "Screenshots";
            break;
        case Dialog::recordings:
            folder_name_ = "Recordings";
            break;
        default:
            folder_name_ = {};
            break;
        }
    }
    if (close) {
        display_ = settings_->display();
        show_menu();
    } else if (settings_->take_redraw())
        place_settings();
    return true;
}

namespace {

/// Names a package's folder in the Uninstall question.
///
/// @param installed the installed package
/// @return the folder and its parent, as Mods/ridge; the folder alone when it
///   has no parent; the package key when it has no folder
std::string package_folder_label(const library::Installed& installed) {
    const std::filesystem::path& folder = installed.folder;
    const std::string name = oa::platform::path_to_utf8(folder.filename());
    const std::string parent = oa::platform::path_to_utf8(folder.parent_path().filename());
    if (!parent.empty() && !name.empty())
        return parent + "/" + name;
    if (!name.empty())
        return name;
    return installed.key;
}

} // namespace

void Overlay::show_library_question(kit::Question asked, bool as_notice) {
    library_prompt_ = true;
    notice_ = as_notice;
    question_ = std::make_unique<kit::Question>(std::move(asked));
    place_prompt();
}

bool Overlay::begin_uninstall(const library::EntryId& entry) {
    if (!model_)
        return false;
    const library::Entry* found = library::find_entry(*model_, entry);
    if (found == nullptr || found->installed == nullptr)
        return false;
    const library::UninstallStep step = library::uninstall_step(*model_, *found);
    if (step == library::UninstallStep::off)
        return false;
    if (step != library::UninstallStep::ask) {
        show_library_question(library::uninstall_notice(*found, step, model_->text), true);
        return true;
    }
    pending_uninstall_ = entry;
    show_library_question(
        library::uninstall_question(
            *model_, *found, package_folder_label(*found->installed), model_->text
        ),
        false
    );
    return true;
}

void Overlay::apply_uninstall(const library::EntryId& entry) {
    if (!model_ || !hooks.act_on_package) {
        if (model_)
            layout();
        return;
    }
    const PackageActionResult done =
        hooks.act_on_package(hooks.context, library::Action::uninstall, *model_, entry);
    const library::Entry* still = library::find_entry(*model_, entry);
    if (done.blocked && *done.blocked != library::UninstallStep::ask &&
        *done.blocked != library::UninstallStep::off && still != nullptr) {
        show_library_question(library::uninstall_notice(*still, *done.blocked, model_->text), true);
        return;
    }
    if (!done.reload) {
        const std::string name =
            still != nullptr ? std::string(library::entry_name(*still)) : entry.key;
        show_library_question(
            library::uninstall_failed_notice(
                name, done.problem.value_or(library::UninstallProblem::not_moved), model_->text
            ),
            true
        );
        return;
    }
    load_packages(false);
}

bool Overlay::answer_library_prompt(kit::QuestionAnswer answer) {
    const bool notice = notice_;
    const bool confirm = !notice && question_ && answer.button == question_->primary_button;
    const library::EntryId entry = pending_uninstall_.value_or(library::EntryId{});
    library_prompt_ = false;
    notice_ = false;
    question_.reset();
    pending_uninstall_.reset();
    if (notice || !confirm) {
        if (model_)
            layout();
        else
            show_menu();
        return true;
    }
    apply_uninstall(entry);
    return true;
}

bool Overlay::answer(kit::QuestionAnswer answer) {
    if (answer.action != kit::QuestionAction::none)
        ++revision_;
    if (answer.action == kit::QuestionAction::answered) {
        if (library_prompt_)
            return answer_library_prompt(answer);
        if (notice_)
            folder_request_ = answer.button != question_->cancel_button;
        else if (answer.button == question_->primary_button)
            switching_ =
                press_game(library::GameSlot::totala, request_.during_match, current_games());
        if (!switching_)
            show_menu();
    }
    return true;
}

void Overlay::place_prompt() {
    auto& prompt = *question_;
    measure();
    question_fonts_.modern = fonts_.get();
    prompt.size_class = question_fonts_.size_class = room_.size_class;
    const auto placed = kit::place_question(prompt, &question_fonts_);
    question_height_ = placed.height;
    list_ = kit::question_list(prompt, &question_fonts_);
    centre({placed.width, placed.height});
}

void Overlay::notice(const char* id, std::string title, std::string body, bool offer_folder) {
    show_menu();
    screen_ = {};
    screen_.id = id;
    screen_.tone = menu_.tone;
    notice_ = true;
    other_folder_ = false;
    folder_name_ = {};
    question_ = std::make_unique<kit::Question>();
    auto& prompt = *question_;
    prompt.title = std::move(title);
    prompt.lead = std::move(body);
    prompt.buttons.push_back({std::string(interface_text("OK")), true, "ok"});
    if (offer_folder)
        prompt.buttons.push_back({std::string(interface_text("Open folder")), false, "open"});
    place_prompt();
}

bool Overlay::take_folder_request() noexcept {
    return std::exchange(folder_request_, false);
}

bool Overlay::take_atlas_request() noexcept {
    return std::exchange(atlas_request_, false);
}

bool Overlay::take_key_bindings_request() noexcept {
    return std::exchange(key_bindings_request_, false);
}

std::optional<engine_settings::ScreenSize> Overlay::take_screen_size() noexcept {
    return settings_ ? settings_->take_screen_size() : std::nullopt;
}

bool Overlay::take_language_change() noexcept {
    return std::exchange(language_changed_, false);
}

bool Overlay::escape_opens_menu() const {
    if (settings_)
        return settings_->escape_opens_menu();
    return (hooks.settings || request_.profile) &&
           active_settings(hooks, request_.profile).escape_opens_menu;
}

bool Overlay::open_settings() {
    return !modal() && handle(Action::open_settings);
}

bool Overlay::handle(Action action) {
    if (action == Action::cancel && screen_.kingdoms_main_menu) {
        screen_.focus = -1;
        return true;
    }
    if (action != Action::open_library && action != Action::open_settings &&
        action != Action::confirm_switch)
        return false;
    if (screen_.kingdoms_main_menu)
        menu_.focus = screen_.focus;
    screen_ = {};
    screen_.tone = menu_.tone;
    if (action == Action::open_settings) {
        screen_.id = "oa_settings";
        if (!settings_)
            settings_ = std::make_unique<SettingsDialog>();
        measure();
        const std::string_view panel(menu_.id);
        const engine_settings::GameState game{
            .in_game = request_.during_match,
            .shared_game = request_.during_match &&
                           (panel == "f2menumultiplayer" || panel == "multiplayerexitmenu")
        };
        settings_->open(
            room_.size_class,
            window,
            acceleration,
            fonts_.get(),
            details,
            request_,
            hooks,
            game,
            devices
        );
        settings_open_ = true;
        place_settings();
        return true;
    }
    if (action == Action::confirm_switch) {
        screen_.id = "oa_confirm_switch";
        question_ = std::make_unique<kit::Question>();
        auto& prompt = *question_;
        prompt.word = "game-switch";
        prompt.title = interface_text("Switch to Total Annihilation?");
        prompt.lead = interface_text(
            "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its own "
            "settings, saved games and recordings."
        );
        prompt.buttons = {
            {std::string(interface_text("Cancel")), false, "cancel"},
            {std::string(interface_text("Play")), true, "play"}
        };
        prompt.primary_button = 1;
        prompt.marked = prompt.cancel_button;
        place_prompt();
        return true;
    }
    model_ = std::make_unique<library::Library>();
    model_->text.shown = [](void*, std::string_view word) {
        return oa::data::languages::interface_text(word);
    };
    state_ = {};
    screen_.id = "oa_library";
    if (request_.during_match)
        screen_.locked = "Switch games from the main menu.";
    else if (request_.command_line_chose)
        screen_.locked = "The command line chose this run's game.";
    load_packages(true);
    return true;
}

library::Inputs Overlay::read_library() const {
    library::Inputs inputs;
    inputs.in_match = request_.during_match;
    inputs.games = current_games();
    if (hooks.read_packages) {
        hooks.read_packages(hooks.context, inputs);
        inputs.games.only_section = false;
    } else {
        inputs.games.only_section = true;
    }
    return inputs;
}

void Overlay::load_packages(bool focus_search) {
    library::refresh(*model_, read_library());
    if (focus_search)
        library::focus_tab_search(*model_, state_);
    layout();
    if (model_)
        note_library_tabs(list_, *model_);
}

void Overlay::layout() {
    measure();
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    fonts.size_class = room_.size_class;
    list_ = library::library_layout(*model_, state_, room_, fonts);
    kit::focus_opened(state_.interaction, list_, false);
    centre(library::window_size(room_));
}

bool Overlay::update() {
    if (!model_)
        return false;
    auto games = current_games();
    if (!hooks.read_packages)
        games.only_section = true;
    if (games == model_->inputs.games)
        return false;
    if (hooks.read_packages) {
        load_packages(false);
        return true;
    }
    model_->inputs.games = std::move(games);
    layout();
    return true;
}

bool Overlay::take(const library::ScreenResult& result) {
    if (result.action == library::Action::close) {
        show_menu();
        return true;
    }
    if (result.game)
        switching_ = press_game(*result.game, request_.during_match, model_->inputs.games);
    if (result.action == library::Action::uninstall) {
        if (!begin_uninstall(result.entry) && result.redraw)
            layout();
        return true;
    }
    bool reloaded = false;
    if (result.action && hooks.act_on_package && model_) {
        const PackageActionResult done =
            hooks.act_on_package(hooks.context, *result.action, *model_, result.entry);
        if (done.reload) {
            load_packages(false);
            reloaded = true;
        }
    }
    if (!reloaded && (result.redraw || result.game))
        layout();
    return true;
}

bool Overlay::key(Key key) {
    if (iron_notice_)
        return take_notice(kit::notice_key(*iron_notice_, key));
    if (modal()) {
        if (settings_open_)
            return refresh_settings(settings_->key(key));
        if (question_)
            return answer(kit::question_key(*question_, key));
        return take(library::library_key(*model_, state_, list_, key));
    }
    if (screen_.control_count == 0)
        return false;
    if (screen_.focus < 0) {
        if (screen_.kingdoms_main_menu) {
            const bool backward = key == Key::left || key == Key::up || key == Key::back_tab;
            if (!backward && key != Key::right && key != Key::down && key != Key::tab)
                return false;
            screen_.focus = backward ? screen_.control_count - 1 : 0;
            return true;
        }
        if (key != Key::left && key != Key::right)
            return false;
        screen_.focus = key == Key::left ? 0 : screen_.control_count - 1;
        return true;
    }
    return handle(press_key(screen_, key)) || screen_.focus >= 0;
}

bool Overlay::pad(PadButton button) {
    switch (button) {
    case PadButton::left:
        return key(Key::left);
    case PadButton::right:
        return key(Key::right);
    case PadButton::up:
        return key(Key::up);
    case PadButton::down:
        return key(Key::down);
    case PadButton::accept:
        return key(Key::enter);
    case PadButton::cancel:
        return key(Key::escape);
    }
    return false;
}

bool Overlay::pointer(library::PointerKind kind, int x, int y) {
    const kit::Point point = dialog_point(x, y);
    if (settings_open_)
        return refresh_settings(settings_->pointer(kind, point.x, point.y));
    if (question_) {
        const auto handle_pointer = kind == library::PointerKind::down ? kit::question_pointer_down
                                    : kind == library::PointerKind::up ? kit::question_pointer_up
                                                                       : kit::question_pointer_move;
        return answer(handle_pointer(*question_, point, question_height_, &question_fonts_));
    }
    if (iron_notice_) {
        const auto handle_pointer = kind == library::PointerKind::down ? kit::notice_pointer_down
                                    : kind == library::PointerKind::up ? kit::notice_pointer_up
                                                                       : kit::notice_pointer_move;
        return take_notice(handle_pointer(*iron_notice_, point, notice_height_));
    }
    return take(library::library_pointer(*model_, state_, list_, kind, 1, point, 0));
}

bool Overlay::wheel(int x, int y, float notches) {
    const kit::Point point = dialog_point(x, y);
    if (settings_open_)
        return refresh_settings(settings_->wheel(point.x, point.y, notches));
    if (!model_ || question_)
        return false;
    return take(library::library_wheel(*model_, state_, list_, point, notches));
}

bool Overlay::settings_shortcut() {
    if (modal() || !request_.during_match)
        return false;
    return handle(Action::open_settings);
}

bool Overlay::release(int x, int y) {
    if (iron_notice_)
        return pointer(library::PointerKind::up, x, y);
    if (screen_.mark_held) {
        screen_.mark_held = false;
        hover(x, y);
        if (screen_.focus >= 0)
            return handle(Action::open_settings);
        return true;
    }
    return modal() && pointer(library::PointerKind::up, x, y);
}

bool Overlay::hover(int x, int y) {
    if (iron_notice_)
        return pointer(library::PointerKind::move, x, y);
    if (modal())
        return pointer(library::PointerKind::move, x, y);
    const int before = screen_.focus;
    screen_.focus = -1;
    static_cast<void>(press_touch(screen_, x, y));
    return before != screen_.focus;
}

bool Overlay::touch(int x, int y) {
    if (iron_notice_)
        return pointer(library::PointerKind::down, x, y);
    if (modal())
        return pointer(library::PointerKind::down, x, y);
    const auto action = press_touch(screen_, x, y);
    if (request_.during_match && action == Action::open_settings) {
        screen_.mark_held = true;
        return true;
    }
    return handle(action);
}

void Overlay::show_iron_plague_notice() {
    if (!fonts_)
        fonts_ = oa::platform::text_font::FontStack::open(
            oa::platform::text_font::bundled_font_directory()
        );
    screen_.id = "oa_box_iron_plague_missing";
    iron_notice_ = std::make_unique<kit::Notice>();
    iron_notice_->focus_shown = false;
    iron_notice_->title = std::string(interface_text("Iron Plague"));
    iron_notice_->paragraphs.push_back(
        {std::string(interface_text(
             "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
             "Iron Plague campaign and its maps are not available, and games that allow "
             "Creon cannot be joined."
         )),
         false}
    );
    place_iron_notice();
}

void Overlay::place_iron_notice() {
    measure();
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    iron_notice_->size_class = fonts.size_class = room_.size_class;
    notice_height_ = kit::place_notice(*iron_notice_, &fonts).height;
    list_ = kit::notice_list(*iron_notice_, &fonts);
    centre({kit::metrics_of(room_.size_class).notice_width, notice_height_});
}

bool Overlay::take_notice(kit::NoticeAction action) {
    if (action != kit::NoticeAction::none)
        ++revision_;
    if (action == kit::NoticeAction::closed)
        show_menu();
    return true;
}

} // namespace oa::ui::settings
