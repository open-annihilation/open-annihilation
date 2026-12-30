// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's screen (library_screen.hpp). It calls the Library's own
// functions for layout, drawing and input, and the host's callbacks for
// what only the running game can do.

#include "oa/ui/oa_layer/library_screen.hpp"

#include "check_notes.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <span>

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

namespace kit = oa::ui::kit;
namespace library = oa::ui::library;

namespace {

/// Tells whether the Library may stand where the game is now: on the main
/// menu, or where the game itself allows it.
///
/// @param where where the player is
/// @param game the game's surface
/// @return true when it may
bool library_stands(oa::app::GamePlace where, const oa::app::GameSurface& game) {
    return where == oa::app::GamePlace::main_menu ||
           (game.library_allowed_here != nullptr && game.library_allowed_here(game.context));
}

/// Returns the count that moves when the game's facts for the Library would.
///
/// @param game the game's surface
/// @return the count; none for a game without one
std::optional<uint64_t> facts_generation_of(const oa::app::GameSurface& game) {
    if (game.library_facts_generation == nullptr)
        return std::nullopt;
    return game.library_facts_generation(game.context);
}

} // namespace

const library::Badge* shipped_logo() {
    static const std::optional<library::Badge> logo = []() -> std::optional<library::Badge> {
        oa::app::WindowIcon decoded;
        std::string error;
        if (!oa::app::decode_window_icon(oa::app::window_icon_png(), decoded, error))
            return std::nullopt;
        oa::app::WindowIcon part = oa::app::visible_part(decoded);
        if (part.pixels.empty() || part.width == 0 || part.height == 0)
            return std::nullopt;
        return library::Badge{std::move(part.pixels), part.width, part.height};
    }();
    return logo ? &*logo : nullptr;
}

void bind_library_services(oa::app::EngineServices& engine, LibraryHost* host) noexcept {
    engine.library_host = host;
    engine.open_library = open_library;
    engine.library_mark = library_mark;
    engine.library_update_count = library_update_count;
}

library::Games shown_games(const oa::app::EngineServices& engine) {
    return engine.games != nullptr ? engine.games(engine.context)
                                   : oa::ui::game_switch::requested_games({});
}

library::Games library_games(const LibraryHost& host) {
    if (host.layer == nullptr)
        return shown_games({});
    library::Games games = shown_games(host.layer->engine());
    if (host.layer->game().library_facts == nullptr)
        return games;
    oa::app::LibraryFacts facts;
    host.layer->game().library_facts(host.layer->game().context, facts);
    if (facts.unlisted_name.empty())
        return games;
    // The shell knows only the games that have a row, so one of them stood as
    // the one being played, and as installed because it was.
    for (library::GameRow& row : games.rows)
        if (row.playing)
            row = {};
    games.running = {std::string(facts.base_game), std::string(facts.unlisted_name)};
    return games;
}

void open_library(void* raw, std::optional<library::Tab> tab) {
    if (raw == nullptr)
        return;
    auto& host = *static_cast<LibraryHost*>(raw);
    OaLayer* layer = host.layer;
    if (layer == nullptr)
        return;
    const library::Tab shown = tab.value_or(library::Tab::games);
    const oa::app::GamePlace where = layer->place();
    const bool menu = layer->game_.game_menu_shown != nullptr &&
                      layer->game_.game_menu_shown(layer->game_.context);
    const bool modal = layer->game_.game_modal_shown != nullptr &&
                       layer->game_.game_modal_shown(layer->game_.context);
    const bool paused = where == oa::app::GamePlace::match && menu &&
                        (shown == library::Tab::games || host.match_tabs);
    if (modal || layer->screen_fonts() == nullptr)
        return;
    if (!paused && host.blocked != nullptr && host.blocked(host.context))
        return;
    if (!paused && !library_stands(where, layer->game_))
        return;
    if (host.prepare != nullptr)
        host.prepare(host.context, host, paused);
    host.model.inputs.games = library_games(host);
    host.model.inputs.games.only_section = paused && !host.match_tabs;
    host.model.inputs.in_match = paused;
    if (layer->find(library_screen_name) != nullptr) {
        layer->return_to(library_screen_name);
        host.state.details_page = false;
        library::close_details(host.model);
        library::set_tab(host.model, shown);
        library::focus_tab_search(host.model, host.state);
    } else {
        host.state = {};
        library::set_query(host.model, {});
        library::close_details(host.model);
        library::set_tab(host.model, shown);
        library::focus_tab_search(host.model, host.state);
        layer->push(std::make_unique<LibraryScreen>(host));
    }
    ++host.model_revision;
    FrontButtons& button = layer->front_buttons();
    button.button_hovered = false;
    button.button_pressed = false;
    layer->play_sound(oa::app::LayerSound::open);
}

void note_library_facts(LibraryHost& host) {
    if (host.layer != nullptr)
        host.facts_generation = facts_generation_of(host.layer->game());
}

kit::OaButtonMark library_mark(void* raw) {
    if (raw == nullptr)
        return {};
    auto& host = *static_cast<LibraryHost*>(raw);
    if (host.rebuild != nullptr) {
        const std::optional<uint64_t> built = host.facts_generation;
        note_library_facts(host);
        if (built && host.facts_generation != built)
            host.refreshed = false;
        if (!host.refreshed)
            host.rebuild(host.context, host);
    }
    kit::OaButtonMark mark;
    mark.dot = host.update_count > 0;
    // A fetch that has not yet produced a list has no number to show. Once
    // a list is in, a later fetch keeps that number.
    const bool arriving = host.model.inputs.checking && host.model.inputs.list_age_seconds < 0;
    if (!host.refreshed || arriving) {
        mark.corner = kit::OaButtonCorner::spinner;
        // One place of the spinner stays lit for 6 ticks.
        mark.turn = host.tick / 6u;
        return mark;
    }
    // Nothing added leaves the corner clear: a 0 would only ask what it counts.
    mark.count = library::added_package_count(host.model.inputs);
    if (mark.count != 0)
        mark.corner = kit::OaButtonCorner::count;
    return mark;
}

std::size_t library_update_count(void* raw) {
    if (raw == nullptr)
        return 0;
    return static_cast<const LibraryHost*>(raw)->update_count;
}

LayerPlacement LibraryScreen::placement(const LayerView& view) const {
    if (host_ == nullptr || host_->layer == nullptr)
        return {};
    if (!view.match && !library_stands(host_->layer->place(), host_->layer->game_))
        return {};
    const kit::Frame frame = frame_for(view);
    const kit::Point size = library::window_size(frame);
    if (stands_as_settings(view)) {
        if (view.phone) {
            const auto place = window_placement::phone_window(*view.match_layout);
            return {place.shown, size.x, size.y, place.scale_percent};
        }
        const MatchDialogPlace place = match_place(view);
        return {place.shown, size.x, size.y, place.scale_percent};
    }
    return centred_placement(view, size.x, size.y);
}

bool LibraryScreen::stands_as_settings(const LayerView& view) const {
    return view.match && view.match_layout != nullptr && host_ != nullptr && host_->match_tabs;
}

MatchDialogPlace LibraryScreen::match_place(const LayerView& view) {
    return OaLayer::match_dialog(
        *view.match_layout, view.interface_percent, view.fit_safe_area, view.window_size
    );
}

kit::Frame LibraryScreen::frame_for(const LayerView& view) const {
    kit::Frame phone = view.frame;
    phone.phone = view.phone && (!view.match || stands_as_settings(view));
    if (!stands_as_settings(view))
        return phone;
    if (view.phone) {
        const auto place = window_placement::phone_window(*view.match_layout);
        phone.area = {0, 0, place.size.x, place.size.y};
        phone.scale_percent = place.scale_percent == 0 ? 100 : place.scale_percent;
        return phone;
    }
    const MatchDialogPlace place = match_place(view);
    const kit::Metrics& sized = kit::metrics_of(place.size_class);
    kit::Frame frame = view.frame;
    frame.size_class = place.size_class;
    frame.scale_percent = place.scale_percent == 0 ? 100 : place.scale_percent;
    frame.area = {0, 0, sized.dialog_width, sized.dialog_height};
    return frame;
}

const kit::Fonts* LibraryScreen::drawing_fonts() const {
    return as_settings_ ? host_->layer->screen_fonts(frame_.size_class) : nullptr;
}

void LibraryScreen::lay_out(const LayerView& view) {
    const kit::Frame frame = frame_for(view);
    if (laid_out_ && frame.area.width == frame_.area.width &&
        frame.area.height == frame_.area.height && frame.size_class == frame_.size_class &&
        frame.scale_percent == frame_.scale_percent && frame.phone == frame_.phone)
        return;
    frame_ = frame;
    as_settings_ = stands_as_settings(view);
    laid_out_ = true;
    relay_out();
}

void LibraryScreen::draw(const kit::Canvas& canvas) const {
    if (host_ != nullptr && host_->model_revision != seen_model_)
        const_cast<LibraryScreen*>(this)->relay_out();
    kit::Canvas drawn = canvas;
    if (host_ != nullptr && host_->layer != nullptr)
        drawn.icon = host_->layer->front_buttons().mods_icon();
    library::draw_library(drawn, list_);
}

LayerAnswer LibraryScreen::pointer(
    oa::app::ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach
) {
    return pointer_with_clicks(kind, button, at, finger_reach, 1, 0);
}

LayerAnswer LibraryScreen::pointer_with_clicks(
    oa::app::ScreenInputKind kind,
    uint8_t button,
    kit::Point at,
    int32_t finger_reach,
    uint8_t clicks,
    uint16_t modifiers
) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    library::PointerKind moved = library::PointerKind::move;
    if (kind == oa::app::ScreenInputKind::pointer_down)
        moved = library::PointerKind::down;
    else if (kind == oa::app::ScreenInputKind::pointer_up)
        moved = library::PointerKind::up;
    else if (kind != oa::app::ScreenInputKind::pointer_move)
        return LayerAnswer::none;
    if (moved != library::PointerKind::move) {
        host_->state.row_pick = (modifiers & SDL_KMOD_SHIFT) != 0 ? library::ReplayPick::extend
                                : (modifiers & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0
                                    ? library::ReplayPick::toggle
                                    : library::ReplayPick::only;
    }
    return apply(
        library::library_pointer(
            host_->model, host_->state, list_, moved, button, at, finger_reach, clicks
        )
    );
}

LayerAnswer LibraryScreen::key(kit::Key pressed, uint32_t /*sdl_key*/) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    return apply(library::library_key(host_->model, host_->state, list_, pressed));
}

LayerAnswer LibraryScreen::shortcut(uint32_t /*sdl_key*/, uint16_t /*modifiers*/) {
    if (host_ == nullptr || host_->layer == nullptr || host_->model.key_use.open ||
        host_->model.sign_in.open || host_->model.share_question.open)
        return LayerAnswer::pass;
    namespace bindings = oa::ui::key_bindings;
    const std::span<const bindings::ActionEvent> events = host_->layer->action_events();
    if (const bindings::ActionEvent* settings_action =
            bindings::fired_action(events, "ui.settings");
        settings_action != nullptr && settings_action->phase == bindings::Phase::pressed)
        return apply({.action = library::Action::settings, .redraw = true});
    if (bindings::fired_action(events, "ui.screen-refresh") != nullptr) {
        if (!library::can_check_now(host_->model))
            return LayerAnswer::none;
        return apply({.action = library::Action::check_now, .redraw = true});
    }
    std::optional<library::ScreenCommand> command;
    if (const bindings::ActionEvent* find = bindings::fired_action(events, "ui.screen-find");
        find != nullptr) {
        const bool typed_slash = find->chord.kind == bindings::TriggerKind::character &&
                                 find->chord.character == U'/' && find->chord.modifiers == 0;
        if (!(typed_slash && library::focused_field(host_->state, list_)))
            command = library::ScreenCommand::find;
    }
    if (!command)
        return pad_action(host_->layer->section_action());
    return apply(library::library_command(host_->model, host_->state, list_, *command));
}

LayerAnswer LibraryScreen::pad_action(oa::ui::pad_controls::Action action) {
    if (host_ == nullptr)
        return LayerAnswer::pass;
    std::optional<library::ScreenCommand> command;
    switch (action) {
    case oa::ui::pad_controls::Action::library_search:
        command = library::ScreenCommand::find;
        break;
    case oa::ui::pad_controls::Action::focus_next:
        command = library::ScreenCommand::next_tab;
        break;
    case oa::ui::pad_controls::Action::focus_previous:
        command = library::ScreenCommand::previous_tab;
        break;
    case oa::ui::pad_controls::Action::back:
        command = library::ScreenCommand::back;
        break;
    case oa::ui::pad_controls::Action::library_action:
        command = library::ScreenCommand::first_action;
        break;
    default:
        return LayerAnswer::pass;
    }
    return apply(library::library_command(host_->model, host_->state, list_, *command));
}

LayerAnswer LibraryScreen::pad_stick(float notches) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    return apply(library::library_stick(host_->model, host_->state, list_, notches));
}

LayerAnswer LibraryScreen::wheel(kit::Point at, float notches) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    return apply(library::library_wheel(host_->model, host_->state, list_, at, notches));
}

LayerAnswer LibraryScreen::text(std::string_view utf8) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    return apply(library::library_text(host_->model, host_->state, list_, utf8));
}

std::optional<kit::Rect> LibraryScreen::text_field() const {
    if (host_ == nullptr)
        return std::nullopt;
    return library::focused_field(host_->state, list_);
}

kit::Interaction LibraryScreen::interaction() const {
    if (host_ == nullptr)
        return {};
    return host_->state.interaction;
}

LayerAnswer LibraryScreen::tick() {
    if (host_ == nullptr || host_->layer == nullptr)
        return LayerAnswer::close;
    const oa::app::GamePlace where = host_->layer->place();
    const bool menu = host_->layer->game_.game_menu_shown != nullptr &&
                      host_->layer->game_.game_menu_shown(host_->layer->game_.context);
    const bool paused = where == oa::app::GamePlace::match && menu;
    if ((!paused && !library_stands(where, host_->layer->game_)) ||
        host_->model.inputs.games.only_section != (paused && !host_->match_tabs))
        return LayerAnswer::close;
    bool moved = false;
    if (!host_->model.details_open && host_->state.details_page) {
        host_->state.details_page = false;
        host_->state.menu = library::MenuKind::none;
        moved = true;
    }
    const auto now = static_cast<uint32_t>(SDL_GetTicks());
    uint32_t elapsed = 0;
    if (refresh_clock_started_)
        elapsed = now - refresh_clock_ms_;
    refresh_clock_ms_ = now;
    refresh_clock_started_ = true;
    const std::vector<library::Registry>& registries = host_->model.inputs.registries;
    std::vector<library::RegistryPulse> pulses;
    pulses.reserve(registries.size());
    for (const library::Registry& registry : registries)
        pulses.push_back({registry.id, registry.refreshing, registry.unreachable});
    const bool marks_moved =
        library::step_refresh_marks(host_->state, host_->model.inputs.checking, pulses, elapsed);
    moved = moved || marks_moved;
    if (host_->model_revision == seen_model_ && !moved)
        return LayerAnswer::none;
    relay_out();
    return LayerAnswer::redraw;
}

uint64_t LibraryScreen::revision() const {
    if (host_ != nullptr && host_->model_revision != seen_model_)
        return revision_ + 1;
    return revision_;
}

void LibraryScreen::close(bool /*by_key*/) {
    if (host_ == nullptr)
        return;
    host_->state.drag = {};
    host_->state.tab_drag = {};
    host_->state.menu = library::MenuKind::none;
    if (host_->perform != nullptr)
        host_->perform(host_->context, *host_, nullptr);
}

void LibraryScreen::relay_out() {
    ++revision_;
    if (host_ == nullptr || host_->layer == nullptr) {
        list_ = {};
        return;
    }
    const kit::Fonts* own = drawing_fonts();
    const kit::Fonts* fonts = own != nullptr ? own : host_->layer->screen_fonts();
    if (fonts == nullptr) {
        list_ = {};
        return;
    }
    const bool model_moved = seen_model_ != host_->model_revision;
    seen_model_ = host_->model_revision;
    list_ = library::library_layout(
        host_->model, host_->state, frame_, *fonts, *host_->layer->game().tones
    );
    const kit::ControlId was_focused = host_->state.interaction.focused;
    const bool was_shown = host_->state.interaction.focus_shown;
    // The account questions can open or replace one another between frames.
    // A busy question keeps Cancel while its other controls are disabled.
    if (host_->model.sign_in.open || host_->model.share_question.open) {
        const auto* current = kit::control_of(list_, was_focused);
        if (!current || !current->focusable) {
            auto& ring = host_->state.interaction;
            ring.focused = kit::control_named(
                list_, host_->model.sign_in.open ? "library.sign-in.cancel" : "library.share.cancel"
            );
            ring.focus_shown = true;
            ring.pointer_hid_ring = false;
        }
    }
    kit::focus_opened(host_->state.interaction, list_, host_->layer->always_show_focus());
    if (host_->state.interaction.focused != was_focused ||
        host_->state.interaction.focus_shown != was_shown)
        list_ = library::library_layout(
            host_->model, host_->state, frame_, *fonts, *host_->layer->game().tones
        );
    if (model_moved)
        note_library_tabs(list_, host_->model);
    if (host_->show_rows != nullptr)
        host_->show_rows(host_->context, list_);
}

LayerAnswer LibraryScreen::apply(const library::ScreenResult& result) {
    if (host_ == nullptr)
        return LayerAnswer::none;
    if (host_->perform == nullptr) {
        if (!result.redraw)
            return LayerAnswer::none;
        relay_out();
        return LayerAnswer::redraw;
    }
    OaLayer* layer = host_->layer;
    if (layer != nullptr && result.game) {
        const auto target = *result.game;
        const auto& row = host_->model.inputs.games.rows.at(static_cast<std::size_t>(target));
        if (row.installed && !row.installing) {
            auto asked = library::switch_game_question(host_->model, target);
            QuestionScreen::Host answers;
            answers.answer =
                [layer, host = host_, target, confirm = asked.primary_button](int32_t button) {
                    LayerScreen* screen = layer->find(library_screen_name);
                    if (button != confirm || screen == nullptr)
                        return true;
                    // A row can change while the question is open. Never start a download here.
                    auto& games = host->model.inputs.games;
                    games = library_games(*host);
                    const auto& chosen = games.rows.at(static_cast<std::size_t>(target));
                    if (chosen.installed && !chosen.installing) {
                        const library::ScreenResult play{.redraw = true, .game = target};
                        if (host->perform(host->context, *host, &play) == LayerAnswer::close) {
                            layer->close(screen);
                            // Keep the question on top until the game leaves.
                            return false;
                        }
                    }
                    ++host->model_revision;
                    return true;
                };
            layer->push(
                std::make_unique<QuestionScreen>(
                    *layer, layer->game_screen(), std::move(asked), std::move(answers)
                )
            );
            return LayerAnswer::redraw;
        }
    }
    // A press that opened another screen has had that screen's sound.
    const uint64_t played = layer != nullptr ? layer->sounds_played() : 0;
    const LayerAnswer answer = host_->perform(host_->context, *host_, &result);
    if (layer != nullptr && layer->sounds_played() == played) {
        if (answer == LayerAnswer::close && result.action == library::Action::close)
            layer->play_sound(oa::app::LayerSound::cancel);
        else if (result.clicked)
            layer->play_sound(oa::app::LayerSound::press);
    }
    if (answer == LayerAnswer::redraw)
        relay_out();
    return answer;
}

} // namespace oa::ui::oa_layer
