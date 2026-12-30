// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first-run gate, and the coach marks at Compact, Regular and Large; the
// chosen language card alone marked as the carousel turns; the header's
// mark and name left out in a window; the Locate step's title and button;
// the setup's scale on a window; the game and copying steps' lists,
// which scroll when they do not fit and follow the row they show; and the
// question a changed install asks over the copying step; the walk by keyboard,
// its focus always seen and on the buttons as they are drawn.

#include "oa/ui/first_run/first_run.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/looks.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

using oa::ui::first_run::Ask;
using oa::ui::first_run::Card;
using oa::ui::first_run::CardKind;
using oa::ui::first_run::CatalogueNote;
using oa::ui::first_run::GateFacts;
using oa::ui::first_run::Hold;
using oa::ui::first_run::Leave;
using oa::ui::first_run::Model;
using oa::ui::first_run::PackState;
using oa::ui::first_run::Session;
using oa::ui::first_run::Step;
using oa::ui::first_run::Walk;

bool meets(const oa::ui::kit::Rect& left, const oa::ui::kit::Rect& right) {
    if (left.width <= 0 || left.height <= 0 || right.width <= 0 || right.height <= 0)
        return false;
    const oa::ui::kit::Rect shared = oa::ui::kit::intersect(left, right);
    return shared.width > 0 && shared.height > 0;
}

void expect_hold(GateFacts facts, Hold hold, const char* name) {
    const Hold decided = oa::ui::first_run::decide(facts);
    if (decided != hold) {
        std::fprintf(stderr, "gate %s decided %d\n", name, static_cast<int>(decided));
        OA_CHECK(decided == hold);
    }
}

void check_gate() {
    expect_hold({}, Hold::show, "a played start");
    GateFacts done;
    done.done = true;
    expect_hold(done, Hold::done, "done");
    GateFacts headless;
    headless.headless_check = true;
    headless.unattended = true;
    expect_hold(headless, Hold::headless_check, "headless check");
    GateFacts preferences;
    preferences.preferences_file = true;
    preferences.unattended = true;
    expect_hold(preferences, Hold::preferences_file, "preferences file");
    GateFacts benchmark;
    benchmark.benchmark = true;
    benchmark.unattended = true;
    expect_hold(benchmark, Hold::benchmark, "benchmark");
    GateFacts stage;
    stage.stage = true;
    stage.unattended = true;
    expect_hold(stage, Hold::stage, "stage");
    GateFacts fark;
    fark.fark = true;
    fark.unattended = true;
    expect_hold(fark, Hold::fark, "fark");
    GateFacts unattended;
    unattended.unattended = true;
    expect_hold(unattended, Hold::unattended, "unattended");
    GateFacts forced;
    forced.force = true;
    forced.done = true;
    forced.headless_check = true;
    forced.preferences_file = true;
    forced.benchmark = true;
    forced.stage = true;
    forced.fark = true;
    forced.unattended = true;
    expect_hold(forced, Hold::show, "--first-run");
    OA_CHECK(oa::ui::first_run::hold_reason(Hold::headless_check) == "headless check");
    OA_CHECK(oa::ui::first_run::hold_reason(Hold::preferences_file) == "preferences file");
    OA_CHECK(oa::ui::first_run::hold_reason(Hold::stage) == "stage");
    OA_CHECK(oa::ui::first_run::hold_reason(Hold::fark) == "fark");
    OA_CHECK(oa::ui::first_run::hold_reason(Hold::show).empty());
    OA_CHECK(oa::ui::first_run::step_named("language") == Step::language);
    OA_CHECK(oa::ui::first_run::step_named("game") == Step::game);
    OA_CHECK(oa::ui::first_run::step_named("copying") == Step::copying);
    OA_CHECK(oa::ui::first_run::step_named("online") == Step::online);
    OA_CHECK(oa::ui::first_run::step_named("buttons") == Step::buttons);
    OA_CHECK(!oa::ui::first_run::step_named("language-notice"));
    OA_CHECK(std::string(oa::ui::first_run::preference_key) == "open-annihilation.first-run");
    OA_CHECK(std::string(oa::ui::first_run::preference_done) == "done");
}

Session buttons_session(oa::ui::kit::Rect library, oa::ui::kit::Rect settings) {
    Session session;
    session.model.step = Step::buttons;
    session.model.library_button = library;
    session.model.settings_button = settings;
    session.model.library_count = 2;
    return session;
}

void check_coaches(
    oa::ui::kit::SizeClass size_class, int32_t width, int32_t height, bool short_right
) {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, width, height};
    frame.size_class = size_class;
    frame.scale_percent = 100;
    constexpr int32_t kSide = 48;
    oa::ui::kit::Rect settings{width - 24 - kSide, 16, kSide, kSide};
    oa::ui::kit::Rect library{settings.x - 12 - kSide, 16, kSide, kSide};
    if (short_right) {
        settings = {width - 4 - kSide, 16, kSide, kSide};
        library = {settings.x - 8 - kSide, 16, kSide, kSide};
    }
    const Session session = buttons_session(library, settings);
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.coach_library.width > 0);
    OA_CHECK(scene.coach_settings.width > 0);
    OA_CHECK(oa::ui::kit::wholly_in(scene.coach_library, frame.area));
    OA_CHECK(oa::ui::kit::wholly_in(scene.coach_settings, frame.area));
    OA_CHECK(!meets(scene.coach_library, library));
    OA_CHECK(!meets(scene.coach_library, settings));
    OA_CHECK(!meets(scene.coach_settings, library));
    OA_CHECK(!meets(scene.coach_settings, settings));
    OA_CHECK(!meets(scene.coach_library, scene.coach_settings));
    if (short_right) {
        const bool library_flipped =
            scene.coach_library.x + scene.coach_library.width <= library.x ||
            scene.coach_library.y >= library.y + library.height ||
            scene.coach_library.y + scene.coach_library.height <= library.y;
        OA_CHECK(library_flipped);
    }

    const int32_t card_width = oa::ui::first_run::coach_card_width(size_class);
    const auto placed =
        oa::ui::first_run::place_coaches(frame.area, {}, library, settings, card_width, 96, 96);
    OA_CHECK(!meets(placed.library, library));
    OA_CHECK(!meets(placed.library, settings));
    OA_CHECK(!meets(placed.settings, library));
    OA_CHECK(!meets(placed.settings, settings));
    OA_CHECK(!meets(placed.library, placed.settings));
}

void check_keys() {
    Session session;
    Card english;
    english.tag = "en";
    english.own_name = "English";
    english.english_name = "English";
    english.kind = CardKind::built_in;
    english.current = true;
    Card german;
    german.tag = "de";
    german.own_name = "Deutsch";
    german.english_name = "German";
    german.kind = CardKind::built_in;
    session.model.cards = {english, german};
    session.carousel.selected = 0;
    oa::ui::first_run::bind(session);
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    oa::ui::first_run::ensure_focus(session, scene.list);
    const auto escape = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::escape);
    OA_CHECK(escape.ask == Ask::none);
    const auto right = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::right);
    OA_CHECK(right.redraw);
    OA_CHECK(session.carousel.selected == 1);
    session.model.step = Step::online;
    session.focus_ready = false;
    const auto online = oa::ui::first_run::lay_out(session, frame, nullptr);
    oa::ui::first_run::ensure_focus(session, online.list);
    const auto back = oa::ui::first_run::key(session, online, oa::ui::kit::Key::escape);
    OA_CHECK(back.ask == Ask::back);
    OA_CHECK(session.model.online_on);
    const auto off = oa::ui::first_run::key(session, online, oa::ui::kit::Key::down);
    OA_CHECK(off.ask == Ask::choose_off);
    OA_CHECK(!session.model.online_on);

    Card pack;
    pack.tag = "en-XA";
    pack.own_name = "Pseudo";
    pack.kind = CardKind::pack;
    pack.pack = PackState::downloading;
    session.model.step = Step::language;
    session.model.cards = {english, pack};
    session.model.catalogue = CatalogueNote::none;
    session.carousel.selected = 0;
    session.focus_ready = false;
    oa::ui::first_run::bind(session);
    OA_CHECK(oa::ui::first_run::download_busy(session.model));
    const auto busy = oa::ui::first_run::lay_out(session, frame, nullptr);
    const oa::ui::kit::Control* next =
        oa::ui::kit::control_of(busy.list, oa::ui::first_run::next_id);
    OA_CHECK(next != nullptr && !next->enabled);
    bool saw_card = false;
    for (const oa::ui::kit::Control& control : busy.list.controls) {
        if (control.name == "first-run.language.card.en")
            saw_card = true;
        if (control.name == "first-run.language.skip")
            OA_CHECK(control.enabled);
    }
    OA_CHECK(saw_card);
}

/// The language cards are one stop. Tab and Shift+Tab leave them. With the
/// ring showing, Right still turns the carousel and the focus stays on the
/// card that comes to the middle.
void tab_leaves_the_language_cards() {
    Session session;
    Card english;
    english.tag = "en";
    english.own_name = "English";
    english.english_name = "English";
    english.kind = CardKind::built_in;
    english.current = true;
    Card german;
    german.tag = "de";
    german.own_name = "Deutsch";
    german.english_name = "German";
    german.kind = CardKind::built_in;
    session.model.cards = {english, german};
    session.carousel.selected = 0;
    oa::ui::first_run::bind(session);
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    oa::ui::first_run::ensure_focus(session, scene.list);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::card_id);
    OA_CHECK(!session.interaction.focus_shown);

    const oa::ui::kit::Composite* cards = nullptr;
    for (const oa::ui::kit::Composite& group : scene.list.composites) {
        if (group.id == oa::ui::first_run::language_cards_id)
            cards = &group;
    }
    OA_CHECK(cards != nullptr && cards->name == "first-run.language.cards");
    OA_CHECK(cards != nullptr && !cards->parts.empty());
    int card_stops = 0;
    for (const oa::ui::kit::ControlId stop : scene.list.tab_order) {
        if (stop == oa::ui::first_run::language_cards_id)
            ++card_stops;
    }
    OA_CHECK(card_stops == 1);
    if (cards != nullptr) {
        for (const oa::ui::kit::ControlId part : cards->parts) {
            OA_CHECK(part >= oa::ui::first_run::card_id && part < oa::ui::first_run::source_id);
            bool own_stop = false;
            for (const oa::ui::kit::ControlId stop : scene.list.tab_order) {
                if (stop == part)
                    own_stop = true;
            }
            OA_CHECK(!own_stop);
        }
    }

    const oa::ui::kit::ControlId chosen = oa::ui::first_run::card_id + session.carousel.selected;
    session.interaction.focused = chosen;
    session.interaction.focus_shown = true;
    const auto shown = oa::ui::first_run::lay_out(session, frame, nullptr);
    std::ignore = oa::ui::first_run::key(session, shown, oa::ui::kit::Key::tab);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::next_card_id);
    OA_CHECK(session.interaction.focus_shown);
    OA_CHECK(
        session.interaction.focused < oa::ui::first_run::card_id ||
        session.interaction.focused >= oa::ui::first_run::source_id
    );

    session.interaction.focused = oa::ui::first_run::card_id + session.carousel.selected;
    session.interaction.focus_shown = true;
    const auto backing = oa::ui::first_run::lay_out(session, frame, nullptr);
    std::ignore = oa::ui::first_run::key(session, backing, oa::ui::kit::Key::back_tab);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::previous_id);
    OA_CHECK(session.interaction.focus_shown);

    session.interaction.focused = oa::ui::first_run::card_id + session.carousel.selected;
    session.interaction.focus_shown = true;
    const auto turning = oa::ui::first_run::lay_out(session, frame, nullptr);
    const int32_t before = session.carousel.selected;
    const auto moved = oa::ui::first_run::key(session, turning, oa::ui::kit::Key::right);
    OA_CHECK(moved.redraw);
    OA_CHECK(session.carousel.selected != before);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::card_id + session.carousel.selected);
    OA_CHECK(session.interaction.focus_shown);
}

/// The step line the setup chrome will draw.
///
/// @param scene the layout
/// @return the filled line; empty when the step has no chrome
std::string chrome_step(const oa::ui::first_run::Scene& scene) {
    for (const oa::ui::kit::Item& item : scene.list.items) {
        const auto* look = std::get_if<oa::ui::kit::SetupChromeLook>(&item.look);
        if (look == nullptr)
            continue;
        oa::ui::kit::StepLook step;
        step.name = look->step_name;
        step.pattern = look->step_pattern;
        step.index = look->step_index;
        step.count = look->step_count;
        return oa::ui::kit::step_line(step);
    }
    return {};
}

/// The left footer's words.
///
/// @param scene the layout
/// @return the caption; empty when the step has no chrome
std::string chrome_skip(const oa::ui::first_run::Scene& scene) {
    for (const oa::ui::kit::Item& item : scene.list.items) {
        const auto* look = std::get_if<oa::ui::kit::SetupChromeLook>(&item.look);
        if (look != nullptr)
            return look->skip;
    }
    return {};
}

/// Tells whether a scene draws a line.
///
/// @param scene the layout
/// @param text the line
/// @return true when an item shows it
bool shows_line(const oa::ui::first_run::Scene& scene, std::string_view text) {
    for (const oa::ui::kit::Item& item : scene.list.items)
        if (item.text == text)
            return true;
    return false;
}

/// A fake catalogue that marks a text, so a missed lookup stays English.
///
/// @param scene a step, laid out
/// @param line the line it should show
void expect_line(const oa::ui::first_run::Scene& scene, std::string_view line, bool chrome) {
    const std::string got = chrome ? chrome_step(scene) : std::string{};
    const bool shown = chrome ? got == line : shows_line(scene, line);
    if (!shown) {
        std::fprintf(stderr, "step line: %s\n", chrome ? got.c_str() : "(not in the list)");
        OA_CHECK(shown);
    }
}

/// The step line and the sample Library are looked up. A catalogue that marks
/// each text changes them; the sample changes only when its hook is set.
void check_lookup() {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    frame.scale_percent = 100;
    Session welcome;
    welcome.model.step = Step::language;
    const auto welcome_scene = oa::ui::first_run::lay_out(welcome, frame, nullptr);
    expect_line(welcome_scene, "WELCOME · 1 OF 3", true);
    Session online;
    online.model.step = Step::online;
    expect_line(oa::ui::first_run::lay_out(online, frame, nullptr), "ONLINE · 2 OF 3", true);
    const Session buttons = buttons_session({100, 16, 48, 48}, {160, 16, 48, 48});
    expect_line(
        oa::ui::first_run::lay_out(buttons, frame, nullptr), "THE MAIN MENU · 3 OF 3", false
    );
    Session setup;
    setup.model.walk = Walk::setup;
    setup.model.step = Step::language;
    expect_line(oa::ui::first_run::lay_out(setup, frame, nullptr), "LANGUAGE · 1 OF 4", true);
    setup.model.step = Step::game;
    expect_line(oa::ui::first_run::lay_out(setup, frame, nullptr), "THE GAME · 2 OF 4", true);
    setup.model.step = Step::copying;
    expect_line(oa::ui::first_run::lay_out(setup, frame, nullptr), "COPYING · 2 OF 4", true);
    setup.model.step = Step::online;
    expect_line(oa::ui::first_run::lay_out(setup, frame, nullptr), "ONLINE · 3 OF 4", true);
    setup.model.step = Step::buttons;
    setup.model.library_button = {100, 16, 48, 48};
    setup.model.settings_button = {160, 16, 48, 48};
    expect_line(oa::ui::first_run::lay_out(setup, frame, nullptr), "THE MAIN MENU · 4 OF 4", false);

    Model english;
    const std::string plain = oa::ui::first_run::sample_words(english);
    OA_CHECK(plain.find("Games\n") != std::string::npos);
    OA_CHECK(plain.find("Playing\n") != std::string::npos);
    OA_CHECK(plain.find("~") == std::string::npos);
    // The sample plays the game whose menu is behind it.
    OA_CHECK(plain.find("Total Annihilation\n") != std::string::npos);
    Model kingdoms;
    kingdoms.sample_game = oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false);
    const std::string other = oa::ui::first_run::sample_words(kingdoms);
    OA_CHECK(other.find("Total Annihilation: Kingdoms\n") != std::string::npos);
    OA_CHECK(other.find("Total Annihilation\n") == std::string::npos);
    // The header shows the version that is running.
    kingdoms.sample_engine = {0, 9, 10};
    OA_CHECK(oa::ui::first_run::sample_words(kingdoms).find("v0.9.10\n") != std::string::npos);

    const char* catalogue_text = "[{step} · {index} OF {count}]\n"
                                 "{\n"
                                 "fr=^{step}|{index}|{count}^;\n"
                                 "}\n"
                                 "[WELCOME]\n"
                                 "{\n"
                                 "fr=~WELCOME~;\n"
                                 "}\n"
                                 "[ONLINE]\n"
                                 "{\n"
                                 "fr=~ONLINE~;\n"
                                 "}\n"
                                 "[THE MAIN MENU]\n"
                                 "{\n"
                                 "fr=~THE MAIN MENU~;\n"
                                 "}\n"
                                 "[Games]\n"
                                 "{\n"
                                 "fr=~Games~;\n"
                                 "}\n"
                                 "[Mods]\n"
                                 "{\n"
                                 "fr=~Mods~;\n"
                                 "}\n"
                                 "[Playing]\n"
                                 "{\n"
                                 "fr=~Playing~;\n"
                                 "}\n";
    oa::data::languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add(catalogue_text));
    const oa::data::languages::Language* french = oa::data::languages::find_by_tag("fr");
    OA_CHECK(french != nullptr);
    if (french == nullptr)
        return;
    oa::data::languages::set_interface_language(&catalogue, *french);

    expect_line(oa::ui::first_run::lay_out(welcome, frame, nullptr), "^~WELCOME~|1|3^", true);
    expect_line(oa::ui::first_run::lay_out(online, frame, nullptr), "^~ONLINE~|2|3^", true);
    expect_line(
        oa::ui::first_run::lay_out(buttons, frame, nullptr), "^~THE MAIN MENU~|3|3^", false
    );

    // The catalogue is installed, and the sample still shows English until it
    // uses the same lookup the live Library uses.
    OA_CHECK(oa::ui::first_run::sample_words(english).find("~") == std::string::npos);
    english.sample_text.shown = [](void*, std::string_view text) {
        return oa::data::languages::interface_text(text);
    };
    const std::string marked = oa::ui::first_run::sample_words(english);
    OA_CHECK(marked.find("~Games~\n") != std::string::npos);
    OA_CHECK(marked.find("~Mods~\n") != std::string::npos);
    OA_CHECK(marked.find("~Playing~\n") != std::string::npos);

    oa::data::languages::set_interface_language(nullptr, oa::data::languages::english());
}

Card named_card(std::string_view tag, std::string_view own_name) {
    Card card;
    card.tag = std::string(tag);
    card.own_name = std::string(own_name);
    card.english_name = std::string(own_name);
    card.kind = CardKind::built_in;
    return card;
}

const oa::ui::kit::CarouselSlot* slot_of(const oa::ui::first_run::Scene& scene, int32_t index) {
    for (const oa::ui::kit::CarouselSlot& slot : scene.places)
        if (slot.index == index)
            return &slot;
    return nullptr;
}

void check_wrap_click_and_buttons() {
    Session session;
    session.model.cards = {
        named_card("en", "English"),
        named_card("de", "Deutsch"),
        named_card("es", "Espanol"),
        named_card("fr", "Francais"),
        named_card("it", "Italiano"),
    };
    session.carousel.selected = 0;
    oa::ui::first_run::bind(session);
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    oa::ui::first_run::ensure_focus(session, scene.list);
    const auto left = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::left);
    OA_CHECK(left.redraw);
    OA_CHECK(session.carousel.selected == 4);
    const int32_t started = oa::ui::kit::carousel_index_milli(session.carousel);
    OA_CHECK(started - 4 * 1000 == 1000);
    oa::ui::first_run::tick(session, 20);
    OA_CHECK(oa::ui::kit::carousel_index_milli(session.carousel) < started);

    Session wheeled;
    wheeled.model.cards = session.model.cards;
    wheeled.carousel.selected = 0;
    oa::ui::first_run::bind(wheeled);
    const auto wheel_scene = oa::ui::first_run::lay_out(wheeled, frame, nullptr);
    const auto turned = oa::ui::first_run::wheel(wheeled, wheel_scene, 1.F);
    OA_CHECK(turned.redraw);
    OA_CHECK(wheeled.carousel.selected == 4);
    const int32_t wheel_start = oa::ui::kit::carousel_index_milli(wheeled.carousel);
    oa::ui::first_run::tick(wheeled, 20);
    OA_CHECK(oa::ui::kit::carousel_index_milli(wheeled.carousel) < wheel_start);

    Session picking;
    picking.model.cards = session.model.cards;
    picking.carousel.selected = 0;
    oa::ui::first_run::bind(picking);
    const auto pick_scene = oa::ui::first_run::lay_out(picking, frame, nullptr);
    const oa::ui::kit::CarouselSlot* side = slot_of(pick_scene, 1);
    OA_CHECK(side != nullptr);
    if (side != nullptr) {
        const oa::ui::kit::Point at{
            side->face.x + side->face.width / 2, side->face.y + side->face.height / 2
        };
        const auto down = oa::ui::first_run::pointer(
            picking, pick_scene, oa::ui::first_run::PointerKind::down, at, 0, 2
        );
        OA_CHECK(down.ask == Ask::none);
        const auto up = oa::ui::first_run::pointer(
            picking, pick_scene, oa::ui::first_run::PointerKind::up, at, 0, 2
        );
        OA_CHECK(up.ask == Ask::pick);
        OA_CHECK(up.index == side->index);
        OA_CHECK(picking.carousel.selected == side->index);
    }

    Session centring;
    centring.model.cards = session.model.cards;
    centring.carousel.selected = 0;
    oa::ui::first_run::bind(centring);
    const auto centre_scene = oa::ui::first_run::lay_out(centring, frame, nullptr);
    const oa::ui::kit::CarouselSlot* other = slot_of(centre_scene, 1);
    OA_CHECK(other != nullptr);
    if (other != nullptr) {
        const oa::ui::kit::Point at{
            other->face.x + other->face.width / 2, other->face.y + other->face.height / 2
        };
        std::ignore = oa::ui::first_run::pointer(
            centring, centre_scene, oa::ui::first_run::PointerKind::down, at, 0, 1
        );
        const auto up = oa::ui::first_run::pointer(
            centring, centre_scene, oa::ui::first_run::PointerKind::up, at, 0, 1
        );
        OA_CHECK(up.ask == Ask::none);
        OA_CHECK(up.redraw);
        OA_CHECK(centring.carousel.selected == other->index);
    }

    Session buttons;
    buttons.model.step = Step::buttons;
    buttons.model.cards = session.model.cards;
    const auto button_scene = oa::ui::first_run::lay_out(buttons, frame, nullptr);
    bool saw_skip = false;
    bool saw_back = false;
    bool saw_start = false;
    bool saw_pulse = false;
    for (const oa::ui::kit::Control& control : button_scene.list.controls) {
        if (control.name == "first-run.buttons.skip")
            saw_skip = true;
        if (control.name == "first-run.buttons.back")
            saw_back = true;
        if (control.name == "first-run.buttons.start")
            saw_start = true;
    }
    for (const oa::ui::kit::Item& item : button_scene.list.items) {
        if (item.role == oa::ui::kit::Role::call_to_action &&
            std::holds_alternative<oa::ui::kit::CallToActionLook>(item.look))
            saw_pulse = true;
    }
    OA_CHECK(saw_skip);
    OA_CHECK(saw_back);
    OA_CHECK(saw_start);
    OA_CHECK(saw_pulse);
    buttons.interaction.focused = oa::ui::first_run::back_id;
    const auto enter = oa::ui::first_run::key(buttons, button_scene, oa::ui::kit::Key::enter);
    OA_CHECK(enter.ask == Ask::advance);
    const auto escape = oa::ui::first_run::key(buttons, button_scene, oa::ui::kit::Key::escape);
    OA_CHECK(escape.ask == Ask::advance);
}

/// The caption of Next.
///
/// @param scene the layout
/// @return the caption; empty when Next is not there
std::string next_caption(const oa::ui::first_run::Scene& scene) {
    const oa::ui::kit::Control* next =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::next_id);
    if (next == nullptr)
        return {};
    return next->text;
}

/// The note and Next follow a readable language in the middle, then the
/// language in use. A pack that is not installed leaves both as they are.
void check_centred_language() {
    const char* catalogue_text =
        "[Next]\n"
        "{\n"
        "de=~de-next~;\n"
        "fr=~fr-next~;\n"
        "}\n"
        "[Other languages download from Core Prime.]\n"
        "{\n"
        "de=~de-note~;\n"
        "fr=~fr-note~;\n"
        "}\n"
        "[The first download makes a random install ID, which a later step explains.]\n"
        "{\n"
        "fr=~fr-install~;\n"
        "}\n";
    oa::data::languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add(catalogue_text));
    const oa::data::languages::Language* french = oa::data::languages::find_by_tag("fr");
    const oa::data::languages::Language* german = oa::data::languages::find_by_tag("de");
    OA_CHECK(french != nullptr && german != nullptr);
    if (french == nullptr || german == nullptr)
        return;
    oa::data::languages::set_interface_language(&catalogue, *french);
    OA_CHECK(&oa::data::languages::interface_language() == french);

    Card french_card = named_card("fr", "Francais");
    french_card.current = true;
    Card german_card = named_card("de", "Deutsch");
    Card pack;
    pack.tag = "pt";
    pack.own_name = "Portugues";
    pack.english_name = "Portuguese";
    pack.kind = CardKind::pack;
    pack.pack = PackState::ready;

    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;

    Session session;
    session.model.step = Step::language;
    session.model.cards = {french_card, german_card, pack};
    session.carousel.selected = 1;
    oa::ui::first_run::bind(session);
    const auto centred = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(centred) == "~de-next~");
    OA_CHECK(shows_line(centred, "~de-note~"));
    OA_CHECK(&oa::data::languages::interface_language() == french);

    session.carousel.selected = 0;
    oa::ui::first_run::bind(session);
    const auto home = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(home) == "~fr-next~");
    OA_CHECK(shows_line(home, "~fr-note~"));
    OA_CHECK(!shows_line(home, "~de-note~"));

    session.carousel.selected = 2;
    oa::ui::first_run::bind(session);
    const auto waiting = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(waiting) == "~fr-next~");
    OA_CHECK(shows_line(waiting, "~fr-note~ ~fr-install~"));
    OA_CHECK(!shows_line(waiting, "~de-note~"));
    OA_CHECK(&oa::data::languages::interface_language() == french);

    session.model.step = Step::online;
    session.carousel.selected = 1;
    const auto online = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(online) == "~fr-next~");
    OA_CHECK(!shows_line(online, "~de-note~"));

    oa::data::languages::set_interface_language(nullptr, oa::data::languages::english());
}

/// Presses the left footer button.
///
/// @param session the session
/// @param scene the layout
/// @return what the press asked
oa::ui::first_run::Outcome press_skip(Session& session, const oa::ui::first_run::Scene& scene) {
    const oa::ui::kit::Control* skip =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::skip_id);
    OA_CHECK(skip != nullptr && skip->enabled);
    const oa::ui::kit::Point at{
        skip->rect.x + skip->rect.width / 2, skip->rect.y + skip->rect.height / 2
    };
    std::ignore =
        oa::ui::first_run::pointer(session, scene, oa::ui::first_run::PointerKind::down, at, 0, 1);
    return oa::ui::first_run::pointer(session, scene, oa::ui::first_run::PointerKind::up, at, 0, 1);
}

/// Quit on every step of a first start, Skip on every step of a re-run.
/// The footer buttons stay inside the window, at Settings' button size.
void check_leave_word() {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    const Step welcome_steps[] = {Step::language, Step::online};
    Session again;
    again.model.leave = Leave::skip;
    again.model.walk = Walk::welcome;
    for (const Step step : welcome_steps) {
        again.model.step = step;
        const auto scene = oa::ui::first_run::lay_out(again, frame, nullptr);
        OA_CHECK(chrome_skip(scene) == "Skip");
        Session pressed = again;
        OA_CHECK(press_skip(pressed, scene).ask == Ask::skip);
    }

    const Step setup_steps[] = {Step::language, Step::game, Step::copying, Step::online};
    Session first;
    first.model.leave = Leave::quit;
    first.model.walk = Walk::setup;
    first.model.copy.running = true;
    for (const Step step : setup_steps) {
        first.model.step = step;
        const auto scene = oa::ui::first_run::lay_out(first, frame, nullptr);
        OA_CHECK(chrome_skip(scene) == "Quit");
        const oa::ui::kit::Control* skip =
            oa::ui::kit::control_of(scene.list, oa::ui::first_run::skip_id);
        OA_CHECK(skip != nullptr && skip->text == "Quit");
        OA_CHECK(skip->rect.height == oa::ui::kit::compact_metrics.button_height);
        OA_CHECK(skip->rect.width >= oa::ui::kit::compact_metrics.button_width);
        Session pressed = first;
        OA_CHECK(press_skip(pressed, scene).ask == Ask::quit);
    }

    const int32_t sizes[][2] = {{640, 480}, {1280, 720}, {1344, 838}};
    for (const auto& size : sizes) {
        oa::ui::kit::Frame room;
        room.area = {0, 0, size[0], size[1]};
        room.size_class = oa::ui::kit::size_class_of(size[0], size[1]);
        room.scale_percent = 100;
        Session session;
        session.model.leave = Leave::quit;
        session.model.walk = Walk::setup;
        session.model.step = Step::language;
        const auto scene = oa::ui::first_run::lay_out(session, room, nullptr);
        for (const oa::ui::kit::Control& control : scene.list.controls) {
            const std::string_view name = control.name;
            const bool footer =
                name.ends_with(".skip") || name.ends_with(".back") || name.ends_with(".next");
            if (!footer)
                continue;
            const int32_t right = control.rect.x + control.rect.width;
            const int32_t bottom = control.rect.y + control.rect.height;
            OA_CHECK(control.rect.x >= oa::ui::kit::compact_metrics.padding);
            OA_CHECK(control.rect.y >= 0);
            OA_CHECK(right <= size[0] - oa::ui::kit::compact_metrics.edge);
            OA_CHECK(bottom <= size[1]);
            OA_CHECK(control.rect.height == oa::ui::kit::compact_metrics.button_height);
            OA_CHECK(control.rect.width >= oa::ui::kit::compact_metrics.button_width);
        }
    }
}

/// Offers one game on the game step, copied from the places it lists.
///
/// @param[in,out] session the session
/// @param title the step's title, in the language shown
/// @return the game
oa::ui::first_run::GameOffer& offer_one_game(Session& session, std::string title) {
    auto& offer = session.model.games[0];
    offer.token = "totala";
    offer.name = "Total Annihilation";
    offer.title = std::move(title);
    offer.offered = true;
    oa::ui::first_run::choose_how(offer, oa::ui::first_run::How::copy);
    return offer;
}

/// The game step's column is Settings' panel, and its rows leave room between them.
void check_game_column() {
    using oa::ui::first_run::GameSource;
    using oa::ui::first_run::SourceChip;
    using oa::ui::first_run::SourceMark;
    const int32_t sizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}};
    for (const auto& size : sizes) {
        oa::ui::kit::Frame frame;
        frame.area = {0, 0, size[0], size[1]};
        frame.size_class = oa::ui::kit::size_class_of(size[0], size[1]);
        frame.scale_percent = 100;
        Session session;
        session.model.leave = Leave::quit;
        session.model.walk = Walk::setup;
        session.model.step = Step::game;
        GameSource fuller;
        fuller.title = "setup-full.exe";
        fuller.detail = "~/Downloads";
        fuller.mark = SourceMark::gog;
        fuller.bytes = 1'040'000'000;
        fuller.chips = {
            SourceChip{"Total Annihilation 3.1c", true},
            SourceChip{"Campaign", true},
            SourceChip{"Core Contingency", true},
            SourceChip{"Battle Tactics", true},
            SourceChip{"Music", true},
        };
        GameSource thinner;
        thinner.title = "setup-thin.exe";
        thinner.detail = "~/Downloads";
        thinner.mark = SourceMark::gog;
        thinner.bytes = 303'000'000;
        thinner.chips = {
            SourceChip{"Total Annihilation 3.1c", true},
            SourceChip{"Music", true},
        };
        auto& offer = offer_one_game(session, "Locate Total Annihilation Game Files");
        offer.sources.push_back(std::move(fuller));
        offer.sources.push_back(std::move(thinner));
        offer.source = 0;
        const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
        const oa::ui::kit::Control* first =
            oa::ui::kit::control_of(scene.list, oa::ui::first_run::source_id);
        const oa::ui::kit::Control* second =
            oa::ui::kit::control_of(scene.list, oa::ui::first_run::source_id + 1);
        const int32_t edge =
            oa::ui::kit::compact_metrics.edge + oa::ui::kit::compact_metrics.padding;
        const int32_t band = std::max(size[0] - 2 * edge, int32_t{0});
        const oa::ui::kit::Metrics& metrics = oa::ui::kit::metrics_of(frame.size_class);
        const int32_t column = std::min(band, metrics.dialog_width);
        if (first == nullptr || second == nullptr) {
            OA_CHECK(first != nullptr && second != nullptr);
            continue;
        }
        OA_CHECK(first->rect.width == column);
        OA_CHECK(second->rect.width == column);
        OA_CHECK(first->rect.x == edge + std::max((band - column) / 2, int32_t{0}));
        OA_CHECK(second->rect.y == first->rect.y + first->rect.height + metrics.padding);
        OA_CHECK(first->rect.height > oa::ui::kit::choice_card_height());
        OA_CHECK(!meets(first->rect, second->rect));
        // What a place holds is plain text, not something to press.
        for (const oa::ui::kit::Item& item : scene.list.items)
            OA_CHECK(item.role != oa::ui::kit::Role::pill);
        const oa::ui::kit::Control* locate =
            oa::ui::kit::control_of(scene.list, oa::ui::first_run::locate_id);
        OA_CHECK(locate != nullptr);
        if (locate == nullptr)
            continue;
        OA_CHECK(locate->rect.height == oa::ui::kit::compact_metrics.button_height);
        OA_CHECK(locate->rect.y == second->rect.y + second->rect.height + metrics.padding);
        // As wide as the footer makes a button of the same words: Quit's and
        // Back's insets either side of the estimated caption.
        oa::ui::kit::SetupChromeLook same;
        same.width = size[0];
        same.height = size[1];
        same.skip = locate->text;
        const oa::ui::kit::SetupButtons footer = oa::ui::kit::setup_buttons(nullptr, same);
        OA_CHECK(locate->rect.width == footer.skip.width);
        OA_CHECK(locate->rect.height == footer.skip.height);
        OA_CHECK(
            locate->rect.width >= oa::ui::kit::estimated_width(locate->text) +
                                      2 * oa::ui::kit::compact_metrics.choice_text_inset
        );
        OA_CHECK(locate->rect.x == first->rect.x + (column - locate->rect.width) / 2);
        OA_CHECK(scene.title_text == "Locate Total Annihilation Game Files");
    }
}

/// The right-hand button's style on a laid-out step, or plain when the chrome is absent.
oa::ui::kit::ButtonStyle next_style(const oa::ui::first_run::Scene& scene) {
    for (const oa::ui::kit::Item& item : scene.list.items) {
        if (item.role != oa::ui::kit::Role::setup_chrome)
            continue;
        if (const auto* look = std::get_if<oa::ui::kit::SetupChromeLook>(&item.look))
            return look->next_style;
    }
    return oa::ui::kit::ButtonStyle::plain;
}

/// A finished copy says so, with its size and that it was checked, names what
/// is not a plain match, and counts down.
void check_copying_layout() {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;

    Session session;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    session.model.step = Step::copying;
    session.model.copy.from = "GOG";
    session.model.copy.overall = "303 MB copied";
    session.model.copy.done = 1000;
    session.model.copy.whole = 1000;
    session.model.copy.checked = true;
    session.model.copy.verdict = "All files match";
    session.copy_continue_ms = 3000;

    oa::ui::first_run::CopyBundle base;
    base.name = "Total Annihilation 3.1c";
    base.amount = "All files match";
    base.bytes = base.bytes_done = 219'000'000;
    base.done = 1000;
    base.whole = 1000;
    base.phase = oa::ui::first_run::CopyPhase::done;
    oa::ui::first_run::CopyBundle music;
    music.name = "Music";
    music.amount = "17 of 18 tracks";
    music.bytes = music.bytes_done = 84'000'000;
    music.done = 1000;
    music.whole = 1000;
    music.phase = oa::ui::first_run::CopyPhase::done;
    music.note = true;
    session.model.copy.bundles.push_back(std::move(base));
    session.model.copy.bundles.push_back(std::move(music));

    const auto finished = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(finished) == "Continue · 3");
    OA_CHECK(next_style(finished) == oa::ui::kit::ButtonStyle::accent);
    OA_CHECK(finished.title_text == "Total Annihilation is ready");
    OA_CHECK(shows_line(finished, "303 MB copied"));
    OA_CHECK(shows_line(finished, "Every file was checked."));
    // One line for all that match; each part keeps its own size.
    OA_CHECK(!shows_line(finished, "All files match"));
    OA_CHECK(shows_line(finished, "219 MB") && shows_line(finished, "84 MB"));
    OA_CHECK(shows_line(finished, "17 of 18 tracks"));
    // What a stopped copy does is not said of one that has ended.
    OA_CHECK(!shows_line(finished, "If OA stops, the copy carries on from here next time."));
    bool panel = false;
    int32_t panel_width = 0;
    for (const oa::ui::kit::Item& item : finished.list.items) {
        if (item.role == oa::ui::kit::Role::fill && item.colour == oa::ui::kit::colour::list) {
            panel = true;
            panel_width = item.rect.width;
        }
        if (item.role == oa::ui::kit::Role::bevel && item.colour == oa::ui::kit::colour::edge_light)
            OA_CHECK(item.rect.width == panel_width || panel_width == 0);
    }
    OA_CHECK(panel);
    bool inner_bar = false;
    for (const oa::ui::kit::Item& item : finished.list.items) {
        if (item.role != oa::ui::kit::Role::progress || item.rect.height != 6)
            continue;
        inner_bar = item.rect.width == panel_width - 2 * oa::ui::kit::compact_metrics.padding;
    }
    OA_CHECK(inner_bar);
    bool tracks_hint = false;
    for (const oa::ui::kit::Item& item : finished.list.items) {
        if (item.text == "17 of 18 tracks")
            tracks_hint = item.colour == oa::ui::kit::colour::hint;
    }
    OA_CHECK(tracks_hint);

    session.model.copy.checked = false;
    session.model.copy.running = true;
    session.model.copy.verdict.clear();
    session.copy_continue_ms = -1;
    session.model.copy.overall = "94.9 MB of 303 MB · 31%";
    session.model.copy.bundles.front().phase = oa::ui::first_run::CopyPhase::copying;
    session.model.copy.bundles.front().bytes_done = 94'900'000;
    const auto running = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(running) == "Pause");
    OA_CHECK(next_style(running) == oa::ui::kit::ButtonStyle::plain);
    OA_CHECK(running.title_text == "Copying Total Annihilation");
    OA_CHECK(shows_line(running, "94.9 MB of 219 MB"));

    session.model.copy.checked = true;
    session.model.copy.running = false;
    session.model.copy.hashing = false;
    session.model.copy.paused = false;
    session.model.copy.verdict = "All files match";
    session.model.copy.bundles.front().phase = oa::ui::first_run::CopyPhase::done;
    session.copy_continue_armed = true;
    session.copy_continue_stopped = false;
    session.copy_continue_ms = -1;
    oa::ui::first_run::tick(session, 16);
    OA_CHECK(session.copy_continue_ms == oa::ui::first_run::copy_continue_wait_ms);
    oa::ui::first_run::tick(session, 1000);
    OA_CHECK(session.copy_continue_ms == oa::ui::first_run::copy_continue_wait_ms - 1000);
    const auto counting = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(next_caption(counting) == "Continue · 2");

    std::ignore = oa::ui::first_run::pointer(
        session, counting, oa::ui::first_run::PointerKind::move, {20, 20}, 0, 1
    );
    OA_CHECK(session.copy_continue_ms == oa::ui::first_run::copy_continue_wait_ms - 1000);
    Session wheeled = session;
    std::ignore = oa::ui::first_run::wheel(wheeled, counting, 1.F);
    OA_CHECK(wheeled.copy_continue_stopped);
    Session pressed = session;
    std::ignore = oa::ui::first_run::pointer(
        pressed, counting, oa::ui::first_run::PointerKind::down, {4, 4}, 0, 1
    );
    OA_CHECK(pressed.copy_continue_stopped);
    std::ignore = oa::ui::first_run::key(session, counting, oa::ui::kit::Key::tab);
    OA_CHECK(session.copy_continue_stopped);
    OA_CHECK(session.copy_continue_ms < 0);
    oa::ui::first_run::tick(session, 1000);
    OA_CHECK(session.copy_continue_ms < 0);

    Session differing = session;
    differing.copy_continue_stopped = false;
    differing.copy_continue_armed = true;
    differing.copy_continue_ms = -1;
    differing.model.copy.bundles.front().phase = oa::ui::first_run::CopyPhase::differ;
    oa::ui::first_run::tick(differing, 16);
    OA_CHECK(differing.copy_continue_ms < 0);

    Session waiting = session;
    waiting.copy_continue_stopped = false;
    waiting.copy_continue_armed = false;
    waiting.copy_continue_ms = -1;
    waiting.model.copy.bundles.front().phase = oa::ui::first_run::CopyPhase::done;
    oa::ui::first_run::tick(waiting, 16);
    OA_CHECK(waiting.copy_continue_ms < 0);

    oa::ui::kit::Frame narrow;
    narrow.area = {0, 0, 640, 480};
    narrow.size_class = oa::ui::kit::size_class_of(640, 480);
    Session crowded = session;
    crowded.copy_continue_ms = 3000;
    crowded.model.copy.bundles.front().phase = oa::ui::first_run::CopyPhase::done;
    const auto small = oa::ui::first_run::lay_out(crowded, narrow, nullptr);
    const oa::ui::kit::Control* skip =
        oa::ui::kit::control_of(small.list, oa::ui::first_run::skip_id);
    const oa::ui::kit::Control* back =
        oa::ui::kit::control_of(small.list, oa::ui::first_run::back_id);
    const oa::ui::kit::Control* next =
        oa::ui::kit::control_of(small.list, oa::ui::first_run::next_id);
    OA_CHECK(skip != nullptr && back != nullptr && next != nullptr);
    OA_CHECK(next->text == "Continue · 3");
    OA_CHECK(!meets(skip->rect, back->rect));
    OA_CHECK(!meets(back->rect, next->rect));
    OA_CHECK(!meets(skip->rect, next->rect));
}

/// Where the parts of a copying step stand.
///
/// @param scene the layout
/// @return the tops of its title, the whole copy's bar, the list and the names
/// in it, and the line that says where the copies go
std::vector<int32_t> standing(const oa::ui::first_run::Scene& scene) {
    std::vector<int32_t> tops{scene.title.y};
    for (const oa::ui::kit::Item& item : scene.list.items) {
        if ((item.role == oa::ui::kit::Role::progress && item.rect.height == 8 &&
             item.rect.width > 400) ||
            item.role == oa::ui::kit::Role::bevel || item.text == "Total Annihilation 3.1c" ||
            item.text == "Music" || item.text.starts_with("To Games"))
            tops.push_back(item.rect.y);
    }
    return tops;
}

/// Nothing moves from the press of Copy the game to the check's end: each
/// line has its place while it is empty, and a row its height in any phase.
/// Each phase says what goes on, and only a copy takes Pause.
void the_copy_stands_still() {
    namespace first_run = oa::ui::first_run;
    for (const auto& [wide, high] : {std::pair{640, 480}, std::pair{960, 540}}) {
        const auto frame = first_run::setup_frame(wide, high, 100, true);
        Session session;
        session.model.walk = Walk::setup;
        session.model.leave = Leave::quit;
        session.model.step = Step::copying;
        auto& copy = session.model.copy;
        copy.from = "totala.dmg";
        copy.running = true;
        copy.opening = true;
        copy.whole = 1000;
        first_run::CopyBundle base;
        base.name = "Total Annihilation 3.1c";
        base.bytes = 219'000'000;
        base.whole = 1000;
        first_run::CopyBundle music = base;
        music.name = "Music";
        music.bytes = 84'000'000;
        copy.bundles = {base, music};

        // While the place opens: a word, a bar that moves, and Pause.
        const auto opening = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(shows_line(opening, "Opening totala.dmg…"));
        OA_CHECK(shows_line(opening, "219 MB") && shows_line(opening, "84 MB"));
        OA_CHECK(first_run::moves_by_itself(session));
        const auto moving_part = [](const first_run::Scene& scene) {
            for (const oa::ui::kit::Item& item : scene.list.items) {
                const auto* bar = std::get_if<oa::ui::kit::ProgressLook>(&item.look);
                if (bar != nullptr && item.rect.height == 8 && bar->done > 0)
                    return item.rect.x;
            }
            return int32_t{-1};
        };
        session.pulse_ms = 500;
        const int32_t early = moving_part(first_run::lay_out(session, frame, nullptr));
        session.pulse_ms = 900;
        const int32_t late = moving_part(first_run::lay_out(session, frame, nullptr));
        OA_CHECK(early >= 0 && late > early);

        // Even a redraw during a pause must leave the bar where it stopped.
        copy.paused = true;
        first_run::tick(session, 300);
        const auto held = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(shows_line(held, "Paused"));
        OA_CHECK(!first_run::moves_by_itself(session));
        OA_CHECK(moving_part(held) == late);
        copy.paused = false;
        OA_CHECK(first_run::moves_by_itself(session));
        first_run::tick(session, 200);
        OA_CHECK(moving_part(first_run::lay_out(session, frame, nullptr)) > late);

        copy.opening = false;
        copy.overall = "94.9 MB of 303 MB · 31%";
        copy.done = 313;
        copy.bundles[0].phase = first_run::CopyPhase::copying;
        copy.bundles[0].bytes_done = 94'900'000;
        copy.bundles[0].done = 433;
        const auto unsaid = first_run::lay_out(session, frame, nullptr);
        copy.remaining = "a few seconds left";
        const auto said = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(shows_line(said, "a few seconds left"));
        OA_CHECK(!first_run::moves_by_itself(session));

        copy.paused = true;
        const auto paused = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(shows_line(paused, "Paused") && !shows_line(paused, "a few seconds left"));
        copy.paused = false;

        copy.hashing = true;
        copy.overall = "Checking the files… 40%";
        const auto checking = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(shows_line(checking, "Checking the files… 40%"));
        OA_CHECK(!shows_line(checking, "a few seconds left"));

        copy.hashing = copy.running = false;
        copy.checked = true;
        copy.verdict = "All files match";
        copy.overall = "303 MB copied";
        copy.bundles[0].phase = copy.bundles[1].phase = first_run::CopyPhase::done;
        copy.bundles[0].amount = "All files match";
        copy.bundles[1].amount = "17 of 18 tracks";
        copy.bundles[1].note = true;
        const auto ended = first_run::lay_out(session, frame, nullptr);

        const std::vector<int32_t> places = standing(opening);
        OA_CHECK(places.size() == 6);
        for (const auto* later : {&unsaid, &said, &paused, &checking, &ended})
            OA_CHECK(standing(*later) == places);
    }
}

/// Two copies one after the other: the step says which of the two this is,
/// and, once it is checked, which game comes next.
void a_copy_says_which_of_two_it_is() {
    namespace first_run = oa::ui::first_run;
    const auto frame = first_run::setup_frame(640, 480, 100, true);
    Session session;
    session.model.walk = Walk::setup;
    session.model.step = Step::copying;
    auto& copy = session.model.copy;
    copy.running = true;
    OA_CHECK(!shows_line(first_run::lay_out(session, frame, nullptr), "Game 1 of 1"));
    copy.games = 2;
    copy.next_game = "Total Annihilation: Kingdoms";
    auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "Game 1 of 2"));
    OA_CHECK(!shows_line(scene, "Every file was checked. Total Annihilation: Kingdoms is next."));
    copy.running = false;
    copy.checked = true;
    copy.verdict = "All files match";
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "Every file was checked. Total Annihilation: Kingdoms is next."));
    copy.game = 2;
    copy.next_game.clear();
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "Game 2 of 2") && shows_line(scene, "Every file was checked."));
    copy.verdict = "1 file differs";
    copy.bundles.resize(1);
    copy.bundles[0].phase = first_run::CopyPhase::differ;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "1 file differs"));
    OA_CHECK(!shows_line(scene, "Every file was checked."));
}

/// The band the step's words share, matching the screen's own band.
oa::ui::kit::Rect content_band(int32_t width, int32_t height) {
    const int32_t left = oa::ui::kit::compact_metrics.edge + oa::ui::kit::compact_metrics.padding;
    const int32_t top = oa::ui::kit::compact_metrics.edge +
                        oa::ui::kit::compact_metrics.header_height + 1 +
                        oa::ui::kit::compact_metrics.padding;
    const int32_t bottom = height - oa::ui::kit::compact_metrics.edge -
                           oa::ui::kit::compact_metrics.footer_height - 1 -
                           oa::ui::kit::compact_metrics.padding;
    return {left, top, std::max(width - 2 * left, int32_t{0}), std::max(bottom - top, int32_t{0})};
}

/// Half a rule over the window face, the painter's mix at 128 of 256.
oa::ui::paint::Rgba expected_floor() {
    const auto channel = [](uint8_t under, uint8_t over) {
        constexpr uint32_t kOpaque = 256;
        constexpr uint32_t kShare = kOpaque / 2;
        const uint32_t painted = uint32_t{over} * kShare + kOpaque / 2;
        return static_cast<uint8_t>((uint32_t{under} * (kOpaque - kShare) + painted) / kOpaque);
    };
    const oa::ui::paint::Rgba panel = oa::ui::kit::olive_tones.panel;
    const oa::ui::paint::Rgba rule = oa::ui::kit::olive_tones.rule;
    return {channel(panel.r, rule.r), channel(panel.g, rule.g), channel(panel.b, rule.b), 255};
}

/// The language step's floor is half a rule at every size and leaves the
/// window's own edge whole. The install ID is mentioned only while a language
/// that would be downloaded is chosen, and nothing moves for it.
void check_language_floor_and_note() {
    const oa::ui::paint::Rgba floor = expected_floor();
    OA_CHECK(floor != oa::ui::kit::olive_tones.rule);
    OA_CHECK(floor != oa::ui::kit::olive_tones.strong_edge);
    const int32_t sizes[][2] = {{640, 480}, {1280, 720}, {1344, 838}};
    for (const auto& size : sizes) {
        oa::ui::kit::Frame frame;
        frame.area = {0, 0, size[0], size[1]};
        frame.size_class = oa::ui::kit::size_class_of(size[0], size[1]);
        Session session;
        session.model.walk = Walk::setup;
        session.model.leave = Leave::quit;
        session.model.step = Step::language;
        session.model.cards.push_back(named_card("en", "English"));
        Card pack = named_card("eo", "Esperanto");
        pack.kind = CardKind::pack;
        session.model.cards.push_back(std::move(pack));
        oa::ui::first_run::bind(session);
        const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
        int rules = 0;
        std::string words;
        for (const oa::ui::kit::Item& item : scene.list.items) {
            if (item.role == oa::ui::kit::Role::rule) {
                ++rules;
                OA_CHECK(item.colour.in(oa::ui::kit::olive_tones) == floor);
                OA_CHECK(item.rect.x >= oa::ui::kit::compact_metrics.edge);
                OA_CHECK(
                    item.rect.x + item.rect.width <= size[0] - oa::ui::kit::compact_metrics.edge
                );
            }
            if (!item.text.empty()) {
                if (!words.empty())
                    words.push_back(' ');
                words += item.text;
            }
        }
        OA_CHECK(rules == 6 + 11);
        OA_CHECK(words.find("Other languages download from Core Prime.") != std::string::npos);
        OA_CHECK(words.find("install ID") == std::string::npos);
        Session chosen = session;
        chosen.carousel.selected = 1;
        const auto offered = oa::ui::first_run::lay_out(chosen, frame, nullptr);
        std::string told;
        for (const oa::ui::kit::Item& item : offered.list.items)
            told += item.text + " ";
        OA_CHECK(told.find("install ID") != std::string::npos);
        OA_CHECK(told.find("later step") != std::string::npos);
        OA_CHECK(offered.carousel.y == scene.carousel.y);
        OA_CHECK(offered.carousel.height == scene.carousel.height);
    }
}

/// Each card names its language once and shows the same parts, and the two
/// ways Chinese is written have a mark each.
void the_language_cards_agree() {
    const auto frame = oa::ui::first_run::setup_frame(1920, 1080, 100, true);
    Session session;
    session.model.walk = Walk::setup;
    session.model.step = Step::language;
    for (const char* tag : {"en", "de", "zh-Hans", "zh-Hant", "eo"}) {
        Card card = named_card(tag, tag);
        card.english_name = std::string(tag) == "en" ? "en" : "in English";
        session.model.cards.push_back(std::move(card));
    }
    oa::ui::first_run::bind(session);
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    const oa::ui::kit::CarouselLook* look = nullptr;
    for (const oa::ui::kit::Item& item : scene.list.items)
        if (const auto* found = std::get_if<oa::ui::kit::CarouselLook>(&item.look))
            look = found;
    OA_CHECK(look != nullptr && look->cards.size() == 5);
    if (look == nullptr || look->cards.size() != 5)
        return;
    OA_CHECK(look->cards[0].own_name == "en" && look->cards[0].english_name.empty());
    OA_CHECK(look->cards[1].english_name == "in English");
    OA_CHECK(look->cards[1].letters == "DE");
    OA_CHECK(look->cards[2].letters == "SC" && look->cards[3].letters == "TC");
    OA_CHECK(look->far_pills);
}

/// Compact leaves the picture well out. Regular and Large keep it.
void check_online_well() {
    const struct Size {
        int32_t width;
        int32_t height;
        bool well;
    } sizes[] = {
        {640, 480, false},
        {800, 500, false},
        {960, 540, true},
        {1280, 720, true},
        {1344, 838, true},
    };

    for (const Size& size : sizes) {
        oa::ui::kit::Frame frame;
        frame.area = {0, 0, size.width, size.height};
        frame.size_class = oa::ui::kit::size_class_of(size.width, size.height);
        Session session;
        session.model.step = Step::online;
        const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
        const oa::ui::kit::Rect band = content_band(size.width, size.height);
        bool saw_well = false;
        int32_t kicker_x = -1;
        int32_t kicker_y = -1;
        int32_t kicker_w = -1;
        int32_t bottom = band.y;
        for (const oa::ui::kit::Item& item : scene.list.items) {
            if (item.role == oa::ui::kit::Role::picture_well)
                saw_well = true;
            if (item.role != oa::ui::kit::Role::setup_chrome)
                bottom = std::max(bottom, item.rect.y + item.rect.height);
            if (item.text == "ONLINE FEATURES") {
                kicker_x = item.rect.x;
                kicker_y = item.rect.y;
                kicker_w = item.rect.width;
            }
        }
        OA_CHECK(saw_well == size.well);
        OA_CHECK((scene.well_inset.width > 0) == size.well);
        if (!size.well) {
            OA_CHECK(kicker_x == band.x);
            // The step stands in the middle of the page: as much room above as below.
            const int32_t above = kicker_y - band.y;
            const int32_t below = band.y + band.height - bottom;
            OA_CHECK(above >= 0 && below >= 0 && std::abs(above - below) <= 12);
            OA_CHECK(kicker_w == band.width);
            OA_CHECK(!scene.sample);
        }
    }
}

/// The look of the carousel a scene draws.
///
/// @param scene the layout
/// @return the look; null when the scene has no carousel
const oa::ui::kit::CarouselLook* carousel_look(const oa::ui::first_run::Scene& scene) {
    for (const oa::ui::kit::Item& item : scene.list.items)
        if (const auto* look = std::get_if<oa::ui::kit::CarouselLook>(&item.look))
            return look;
    return nullptr;
}

/// Checks that the chosen card, and only it, is marked: the focus is on it,
/// the carousel rings it, and no other card is drawn Active.
///
/// @param session the session after ensure_focus
/// @param scene its layout
/// @param speaks true when the step speaks the chosen card's language
/// @param when what the player has just done, for the log
void expect_marked(
    const Session& session, const oa::ui::first_run::Scene& scene, bool speaks, const char* when
) {
    const int32_t chosen = session.carousel.selected;
    const oa::ui::kit::ControlId focused = session.interaction.focused;
    const bool on_chosen = focused == oa::ui::first_run::card_id + chosen;
    const oa::ui::kit::CarouselLook* look = carousel_look(scene);
    bool ringed = look != nullptr && look->chosen == chosen;
    int32_t active = 0;
    bool active_chosen = false;
    if (look != nullptr) {
        for (std::size_t at = 0; at < look->cards.size(); ++at) {
            if (look->cards[at].availability != oa::ui::kit::LanguageAvailability::active)
                continue;
            ++active;
            active_chosen = static_cast<int32_t>(at) == chosen;
        }
    }
    const bool active_right = speaks ? active == 1 && active_chosen : active == 0;
    // The focus ring is drawn around the focused control: the chosen card's face.
    const oa::ui::kit::Control* control = oa::ui::kit::control_of(scene.list, focused);
    const oa::ui::kit::CarouselSlot* slot = slot_of(scene, chosen);
    const bool ring_on_face = control != nullptr && slot != nullptr &&
                              control->rect.x == slot->face.x && control->rect.y == slot->face.y &&
                              control->rect.width == slot->face.width;
    // The focus is on the chosen card from the start, before a key shows its ring.
    const bool marked = on_chosen && ring_on_face;
    if (!marked || !ringed || !active_right) {
        std::fprintf(
            stderr,
            "%s: chosen %d, focus %d, ring %d, %d active\n",
            when,
            chosen,
            static_cast<int>(focused) - static_cast<int>(oa::ui::first_run::card_id),
            look != nullptr ? look->chosen : -2,
            active
        );
    }
    OA_CHECK(marked);
    OA_CHECK(ringed);
    OA_CHECK(active_right);
}

/// Left, left, right on the language carousel: after every key, part way
/// through the move and once it has settled, the box is on the chosen card
/// and no longer around English. The wheel, a press on a side card and a
/// carousel that slides flat do the same.
void check_box_follows_choice() {
    for (const bool flat : {false, true}) {
        Session session;
        session.model.walk = Walk::setup;
        session.model.cards = {
            named_card("en", "English"),
            named_card("de", "Deutsch"),
            named_card("es", "Espanol"),
            named_card("fr", "Francais"),
            named_card("it", "Italiano"),
        };
        session.model.cards[0].current = true;
        session.carousel.selected = 0;
        oa::ui::first_run::bind(session);
        oa::ui::kit::carousel_settle(session.carousel);
        oa::ui::kit::Frame frame;
        frame.area = {0, 0, 1280, 720};
        frame.size_class = oa::ui::kit::SizeClass::large;
        frame.scale_percent = 100;
        frame.reduced_motion = flat;
        auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
        oa::ui::first_run::ensure_focus(session, scene.list);
        expect_marked(session, scene, true, "start");
        const oa::ui::kit::Key keys[] = {
            oa::ui::kit::Key::left, oa::ui::kit::Key::left, oa::ui::kit::Key::right
        };
        for (const oa::ui::kit::Key pressed : keys) {
            const int32_t before = session.carousel.selected;
            const auto moved = oa::ui::first_run::key(session, scene, pressed);
            OA_CHECK(moved.redraw);
            // The carousel moves, and the focus goes with it and shows its ring.
            OA_CHECK(session.carousel.selected != before);
            OA_CHECK(session.interaction.focus_shown);
            oa::ui::first_run::tick(session, oa::ui::kit::carousel_move_ms / 4);
            scene = oa::ui::first_run::lay_out(session, frame, nullptr);
            oa::ui::first_run::ensure_focus(session, scene.list);
            expect_marked(session, scene, true, "moving");
            oa::ui::first_run::tick(session, oa::ui::kit::carousel_move_ms);
            scene = oa::ui::first_run::lay_out(session, frame, nullptr);
            oa::ui::first_run::ensure_focus(session, scene.list);
            expect_marked(session, scene, true, "settled");
        }
        OA_CHECK(session.carousel.selected == 4);
        // English is still the language in use, but is not marked.
        const oa::ui::kit::CarouselLook* look = carousel_look(scene);
        OA_CHECK(look != nullptr);
        if (look != nullptr && !look->cards.empty()) {
            OA_CHECK(look->cards[0].availability == oa::ui::kit::LanguageAvailability::built_in);
            OA_CHECK(look->cards[0].pill == "Built in");
            OA_CHECK(look->cards[4].pill == "Active");
        }

        const auto turned = oa::ui::first_run::wheel(session, scene, -1.F);
        OA_CHECK(turned.redraw);
        oa::ui::first_run::tick(session, oa::ui::kit::carousel_move_ms);
        scene = oa::ui::first_run::lay_out(session, frame, nullptr);
        oa::ui::first_run::ensure_focus(session, scene.list);
        expect_marked(session, scene, true, "wheel");

        const oa::ui::kit::CarouselSlot* side = slot_of(scene, 1);
        OA_CHECK(side != nullptr);
        if (side != nullptr) {
            const oa::ui::kit::Point at{
                side->face.x + side->face.width / 2, side->face.y + side->face.height / 2
            };
            std::ignore = oa::ui::first_run::pointer(
                session, scene, oa::ui::first_run::PointerKind::down, at, 0, 1
            );
            std::ignore = oa::ui::first_run::pointer(
                session, scene, oa::ui::first_run::PointerKind::up, at, 0, 1
            );
            OA_CHECK(session.carousel.selected == 1);
            oa::ui::first_run::tick(session, oa::ui::kit::carousel_move_ms / 2);
            scene = oa::ui::first_run::lay_out(session, frame, nullptr);
            oa::ui::first_run::ensure_focus(session, scene.list);
            expect_marked(session, scene, true, "press");
        }
    }

    // A pack that is not installed is ringed and focused when chosen, and
    // no card is drawn Active: the step still speaks the language in use.
    Session packed;
    packed.model.cards = {named_card("en", "English"), named_card("de", "Deutsch")};
    packed.model.cards[0].current = true;
    Card pack;
    pack.tag = "eo";
    pack.own_name = "Esperanto";
    pack.kind = CardKind::pack;
    pack.size_text = "1.2 MB";
    packed.model.cards.push_back(pack);
    packed.carousel.selected = 0;
    oa::ui::first_run::bind(packed);
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    frame.scale_percent = 100;
    auto scene = oa::ui::first_run::lay_out(packed, frame, nullptr);
    oa::ui::first_run::ensure_focus(packed, scene.list);
    std::ignore = oa::ui::first_run::key(packed, scene, oa::ui::kit::Key::left);
    oa::ui::first_run::tick(packed, oa::ui::kit::carousel_move_ms);
    scene = oa::ui::first_run::lay_out(packed, frame, nullptr);
    oa::ui::first_run::ensure_focus(packed, scene.list);
    OA_CHECK(packed.carousel.selected == 2);
    expect_marked(packed, scene, false, "pack");

    // A focus on an arrow stays on it while the carousel turns.
    packed.interaction.focused = oa::ui::first_run::previous_id;
    std::ignore = oa::ui::first_run::key(packed, scene, oa::ui::kit::Key::left);
    OA_CHECK(packed.interaction.focused == oa::ui::first_run::previous_id);
}

/// In a window the header leaves out the mark and the name, on every step
/// with the setup's header; full screen keeps them.
void check_brand() {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 1280, 720};
    frame.size_class = oa::ui::kit::SizeClass::large;
    frame.scale_percent = 100;
    for (const Step step : {Step::language, Step::game, Step::copying, Step::online}) {
        for (const bool windowed : {false, true}) {
            Session session;
            session.model.walk = Walk::setup;
            session.model.step = step;
            session.model.windowed = windowed;
            const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
            bool saw = false;
            for (const oa::ui::kit::Item& item : scene.list.items) {
                const auto* look = std::get_if<oa::ui::kit::SetupChromeLook>(&item.look);
                if (look == nullptr)
                    continue;
                saw = true;
                OA_CHECK(look->brand == !windowed);
                // One title and one count from the setup's start to its end.
                OA_CHECK(look->page == "Setup");
                OA_CHECK(look->step_count == 4);
            }
            OA_CHECK(saw);
        }
    }
}

/// The setup's scale on the windows its sizes are stated for, and the
/// least it keeps.
void check_setup_scale() {
    using oa::ui::first_run::setup_scale_percent;
    // 640 by 480 and 960 by 540 lay out in their own points.
    OA_CHECK(setup_scale_percent(640, 480, 100, true) == 100);
    OA_CHECK(setup_scale_percent(960, 540, 100, true) == 100);
    // 1280 by 720 holds 960 by 540 at four thirds.
    OA_CHECK(setup_scale_percent(1280, 720, 100, true) == 133);
    OA_CHECK(setup_scale_percent(1920, 1080, 100, true) == 200);
    // A 2x window of 1920 by 1117 points: 3840 by 2234 pixels.
    OA_CHECK(setup_scale_percent(3840, 2234, 200, true) == 400);
    // Whole steps without fractions; the least is kept.
    OA_CHECK(setup_scale_percent(1280, 720, 100, false) == 100);
    OA_CHECK(setup_scale_percent(2560, 1440, 100, false) == 200);
    OA_CHECK(setup_scale_percent(640, 480, 200, true) == 200);
    OA_CHECK(setup_scale_percent(0, 0, 0, true) == 100);

    const struct Window {
        int32_t width;
        int32_t height;
        int32_t density;
    } windows[] = {{640, 480, 1}, {1280, 720, 1}, {1920, 1080, 1}, {1920, 1117, 2}};

    for (const Window& window : windows) {
        const oa::ui::kit::Frame frame = oa::ui::first_run::setup_frame(
            window.width * window.density,
            window.height * window.density,
            window.density * 100,
            true
        );
        // The room never shrinks below 640 by 480, and a larger window keeps
        // Regular's room.
        OA_CHECK(frame.area.width >= 640 && frame.area.height >= 480);
        if (window.width >= 960)
            OA_CHECK(frame.size_class == oa::ui::kit::SizeClass::regular);
        const oa::ui::kit::Rect drawn = oa::ui::kit::to_canvas(frame.area, frame.scale_percent);
        OA_CHECK(drawn.width <= window.width * window.density);
        OA_CHECK(drawn.height <= window.height * window.density);
    }
}

/// The text item of some words.
///
/// @param scene the scene
/// @param words the words
/// @return the item; null when none shows them
const oa::ui::kit::Item* text_item(const oa::ui::first_run::Scene& scene, std::string_view words) {
    for (const oa::ui::kit::Item& item : scene.list.items) {
        if (item.role == oa::ui::kit::Role::text && item.text == words)
            return &item;
    }
    return nullptr;
}

/// Tells whether an item shows whole: it has no clip, or lies inside it.
///
/// @param item the item
/// @return true when none of it is clipped away
bool shows_whole(const oa::ui::kit::Item& item) {
    if (item.clip.width <= 0 || item.clip.height <= 0)
        return true;
    return oa::ui::kit::wholly_in(item.rect, item.clip);
}

/// The copying step of seven bundles, one of them copying.
///
/// @param copying the bundle being copied
/// @return the session
Session seven_bundle_copy(int32_t copying) {
    Session session;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    session.model.step = Step::copying;
    session.model.copy.from = "setup_total_annihilation.exe";
    session.model.copy.overall = "260 MB of 1.04 GB · 25%";
    session.model.copy.done = 250;
    session.model.copy.whole = 1000;
    session.model.copy.running = true;
    const char* names[] = {
        "Total Annihilation 3.1c",
        "Campaign",
        "Core Contingency",
        "Battle Tactics",
        "Music",
        "Units from the developer",
        "Tilesets from the developer",
    };
    for (int32_t index = 0; index < 7; ++index) {
        oa::ui::first_run::CopyBundle row;
        row.name = names[index];
        row.whole = 1000;
        row.bytes = 100'000'000;
        if (index < copying) {
            row.phase = oa::ui::first_run::CopyPhase::done;
            row.done = 1000;
            row.amount = "All files match";
        } else if (index == copying) {
            row.phase = oa::ui::first_run::CopyPhase::copying;
            row.bytes_done = 31'000'000;
            row.done = 310;
        }
        session.model.copy.bundles.push_back(std::move(row));
    }
    return session;
}

/// Finds the first row of the copying step's list that its panel cuts.
///
/// @param scene the layout
/// @return the row's name; empty when every row shows whole or not at all
std::string cut_row(const oa::ui::first_run::Scene& scene) {
    for (const oa::ui::kit::Item& item : scene.list.items) {
        const bool above = item.rect.y + item.rect.height <= item.clip.y;
        const bool below = item.rect.y >= item.clip.y + item.clip.height;
        if (item.role == oa::ui::kit::Role::text && item.clip.height > 0 && !shows_whole(item) &&
            !above && !below)
            return item.text;
    }
    return {};
}

/// The copying step's list scrolls inside its panel by whole rows, above the
/// two lines under it, follows the bundle being copied, and stays where the
/// player scrolls it until the step opens again.
void check_copy_list_scrolls() {
    namespace kit = oa::ui::kit;
    namespace first_run = oa::ui::first_run;
    // Lower than a window can be, for seven rows fit the lowest.
    kit::Frame frame = first_run::setup_frame(640, 480, 100, true);
    OA_CHECK(first_run::lay_out(seven_bundle_copy(0), frame, nullptr).list_scroll.limit == 0);
    frame.area.height = 400;
    Session session = seven_bundle_copy(0);
    first_run::Scene scene = first_run::lay_out(session, frame, nullptr);
    const kit::ScrollArea first = scene.list_scroll;
    OA_CHECK(first.limit > 0);
    OA_CHECK(first.offset == 0);
    const kit::Item* note =
        text_item(scene, "If OA stops, the copy carries on from here next time.");
    const kit::Item* destination =
        text_item(scene, "To Games and Expansions in Documents › Open Annihilation");
    OA_CHECK(note != nullptr && destination != nullptr);
    if (note == nullptr || destination == nullptr)
        return;
    // The panel ends above the note, and where the copies go is under it.
    OA_CHECK(first.view.y + first.view.height <= note->rect.y);
    OA_CHECK(destination->rect.y >= note->rect.y + note->rect.height);
    OA_CHECK(
        destination->rect.y + destination->rect.height <=
        frame.area.height - kit::compact_metrics.edge - kit::compact_metrics.footer_height
    );
    for (const kit::Item& item : scene.list.items) {
        if (item.role == kit::Role::text && item.text == "Tilesets from the developer")
            OA_CHECK(oa::ui::kit::wholly_in(item.clip, first.view));
    }
    const kit::Item* started = text_item(scene, "Total Annihilation 3.1c");
    OA_CHECK(started != nullptr && shows_whole(*started));
    const kit::Item* last = text_item(scene, "Tilesets from the developer");
    OA_CHECK(last != nullptr && !shows_whole(*last));

    // It follows the bundle being copied.
    session = seven_bundle_copy(5);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset > 0);
    const kit::Item* units = text_item(scene, "Units from the developer");
    OA_CHECK(units != nullptr && shows_whole(*units));
    const kit::Item* size = text_item(scene, "31 MB of 100 MB");
    OA_CHECK(size != nullptr && shows_whole(*size));
    OA_CHECK(cut_row(scene).empty());
    // One row to the next.
    const kit::Item* tactics = text_item(scene, "Battle Tactics");
    const kit::Item* tunes = text_item(scene, "Music");
    OA_CHECK(tactics != nullptr && tunes != nullptr);
    if (tactics == nullptr || tunes == nullptr)
        return;
    const int32_t row = tunes->rect.y - tactics->rect.y;
    OA_CHECK(scene.list_scroll.offset % row == 0);

    // The wheel scrolls it, and it stays there as the copy moves on.
    const int32_t followed = scene.list_scroll.offset;
    std::ignore = first_run::wheel(session, scene, 1.F);
    OA_CHECK(session.copy_list.held);
    OA_CHECK(session.copy_list.offset == followed - first_run::list_step);
    session.model.copy.bundles[5].phase = oa::ui::first_run::CopyPhase::done;
    session.model.copy.bundles[6].phase = oa::ui::first_run::CopyPhase::copying;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset == followed - row);
    OA_CHECK(cut_row(scene).empty());

    // Home, End, Page Down, Up and Down.
    std::ignore = first_run::key(session, scene, kit::Key::end);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset == scene.list_scroll.limit);
    std::ignore = first_run::key(session, scene, kit::Key::home);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset == 0);
    std::ignore = first_run::key(session, scene, kit::Key::page_down);
    scene = first_run::lay_out(session, frame, nullptr);
    const int32_t paged = scene.list_scroll.offset;
    OA_CHECK(paged > 0 && cut_row(scene).empty());
    std::ignore = first_run::key(session, scene, kit::Key::up);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset == paged - row);
    std::ignore = first_run::key(session, scene, kit::Key::down);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.list_scroll.offset == paged);

    // Dragging the list moves it with the pointer.
    const kit::Point inside{
        scene.list_scroll.view.x + 40, scene.list_scroll.view.y + scene.list_scroll.view.height / 2
    };
    std::ignore = first_run::key(session, scene, kit::Key::home);
    scene = first_run::lay_out(session, frame, nullptr);
    std::ignore = first_run::pointer(session, scene, first_run::PointerKind::down, inside, 0, 1);
    OA_CHECK(session.copy_list.dragging && !session.copy_list.by_bar);
    std::ignore = first_run::pointer(
        session, scene, first_run::PointerKind::move, {inside.x, inside.y - 20}, 0, 1
    );
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(session.copy_list.offset == 20);
    OA_CHECK(scene.list_scroll.offset == row);
    std::ignore = first_run::pointer(
        session, scene, first_run::PointerKind::up, {inside.x, inside.y - 20}, 0, 1
    );
    OA_CHECK(!session.copy_list.dragging);

    // Dragging the thumb moves the list the other way, further.
    const kit::Rect thumb = scene.list_scroll.thumb(kit::compact_metrics.least_thumb_height);
    const kit::Point grip{thumb.x + thumb.width / 2, thumb.y + thumb.height / 2};
    const int32_t before_thumb = scene.list_scroll.offset;
    std::ignore = first_run::pointer(session, scene, first_run::PointerKind::down, grip, 0, 1);
    OA_CHECK(session.copy_list.dragging && session.copy_list.by_bar);
    std::ignore = first_run::pointer(
        session, scene, first_run::PointerKind::move, {grip.x, grip.y + 60}, 0, 1
    );
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(session.copy_list.offset > before_thumb && cut_row(scene).empty());
    OA_CHECK(scene.list_scroll.offset > before_thumb);
    std::ignore =
        first_run::pointer(session, scene, first_run::PointerKind::up, {grip.x, grip.y + 60}, 0, 1);
    OA_CHECK(!session.copy_list.dragging);

    // The step opening again follows the copy again.
    first_run::reset_copy_continue(session);
    OA_CHECK(!session.copy_list.held && session.copy_list.offset == 0);
    scene = first_run::lay_out(session, frame, nullptr);
    const kit::Item* tilesets = text_item(scene, "Tilesets from the developer");
    OA_CHECK(tilesets != nullptr && shows_whole(*tilesets));

    // After the check the list shows the first bundle that differs.
    session.model.copy.running = false;
    session.model.copy.checked = true;
    session.model.copy.verdict = "1 file differs";
    for (oa::ui::first_run::CopyBundle& bundle : session.model.copy.bundles) {
        bundle.phase = oa::ui::first_run::CopyPhase::done;
        bundle.amount = "All files match";
    }
    session.model.copy.bundles[2].phase = oa::ui::first_run::CopyPhase::differ;
    session.model.copy.bundles[2].amount = "1 file differs";
    scene = first_run::lay_out(session, frame, nullptr);
    const kit::Item* differs = text_item(scene, "Core Contingency");
    OA_CHECK(differs != nullptr && shows_whole(*differs));

    // A list that fits does not scroll, and the wheel leaves it.
    Session two = seven_bundle_copy(0);
    two.model.copy.bundles.resize(2);
    const first_run::Scene fits = first_run::lay_out(two, frame, nullptr);
    OA_CHECK(fits.list_scroll.limit == 0);
    OA_CHECK(fits.list_scroll.view.width == 0);
    std::ignore = first_run::wheel(two, fits, 1.F);
    OA_CHECK(!two.copy_list.held);
    for (const kit::Item& item : fits.list.items)
        OA_CHECK(item.clip.width == 0);
}

/// The footer's three words and which of them take a press.
///
/// @param scene the layout
/// @return the chrome; empty words when the scene has none
oa::ui::kit::SetupChromeLook footer_of(const oa::ui::first_run::Scene& scene) {
    for (const auto& item : scene.list.items) {
        if (const auto* look = std::get_if<oa::ui::kit::SetupChromeLook>(&item.look))
            return *look;
    }
    return {};
}

/// Presses a control with the mouse.
///
/// @param[in,out] session the session
/// @param frame the room
/// @param id the control
/// @return what the setup did
oa::ui::first_run::Outcome
press(Session& session, const oa::ui::kit::Frame& frame, oa::ui::kit::ControlId id) {
    namespace first_run = oa::ui::first_run;
    const first_run::Scene scene = first_run::lay_out(session, frame, nullptr);
    const oa::ui::kit::Control* control = oa::ui::kit::control_of(scene.list, id);
    OA_CHECK(control != nullptr);
    if (control == nullptr)
        return {};
    const oa::ui::kit::Point at{
        control->rect.x + control->rect.width / 2, control->rect.y + control->rect.height / 2
    };
    std::ignore = first_run::pointer(session, scene, first_run::PointerKind::down, at, 0);
    return first_run::pointer(session, scene, first_run::PointerKind::up, at, 0);
}

/// Tells whether a layout has a control.
///
/// @param scene the layout
/// @param id the control
/// @return true when it is there
bool has(const oa::ui::first_run::Scene& scene, oa::ui::kit::ControlId id) {
    return oa::ui::kit::control_of(scene.list, id) != nullptr;
}

/// Counts the texts on a layout that begin with some words, on a card's lines too.
///
/// @param scene the layout
/// @param words the words
/// @return how many
int count_lines(const oa::ui::first_run::Scene& scene, std::string_view words) {
    int count = 0;
    for (const oa::ui::kit::Item& item : scene.list.items) {
        count += item.text.starts_with(words) ? 1 : 0;
        if (const auto* card = std::get_if<oa::ui::kit::ChoiceCardLook>(&item.look))
            count += card->hint.starts_with(words) ? 1 : 0;
    }
    return count;
}

/// One game's ways: pressing one asks the host for it, and Next waits until
/// the way has what it needs.
void check_one_game_ways() {
    namespace first_run = oa::ui::first_run;
    using first_run::How;
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    auto& offer = offer_one_game(session, "Locate Total Annihilation Game Files");
    offer.ways = true;
    offer.demo_offered = true;
    const auto frame = first_run::setup_frame(640, 480, 100, true);
    auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!has(scene, first_run::tick_id));
    OA_CHECK(!has(scene, first_run::way_control(0, How::not_now)));
    OA_CHECK(has(scene, first_run::locate_id));
    // Nothing is found yet, so the button asks for a place, not another one,
    // and the line says what a place can be.
    const auto* asks = oa::ui::kit::control_of(scene.list, first_run::locate_id);
    OA_CHECK(asks != nullptr && asks->text == "Choose where to copy from…");
    OA_CHECK(shows_line(scene, "Choose the disc, the installer or the folder to copy it from."));
    OA_CHECK(!shows_line(scene, "Copies go to Documents › Open Annihilation"));
    // The ways stand in the middle, as the rest of the step does.
    const auto wide =
        first_run::lay_out(session, first_run::setup_frame(1920, 1080, 100, true), nullptr);
    const auto* leftmost =
        oa::ui::kit::control_of(wide.list, first_run::way_control(0, How::locate));
    const auto* rightmost =
        oa::ui::kit::control_of(wide.list, first_run::way_control(0, How::demo));
    OA_CHECK(leftmost != nullptr && rightmost != nullptr);
    if (leftmost != nullptr && rightmost != nullptr) {
        OA_CHECK(leftmost->rect.y == rightmost->rect.y);
        const int32_t before = leftmost->rect.x;
        const int32_t after = wide.width - rightmost->rect.x - rightmost->rect.width;
        OA_CHECK(before - after >= -1 && before - after <= 1);
    }
    OA_CHECK(!footer_of(scene).next_enabled);
    // With no place to copy from, Return is the button that asks for one.
    const auto entered = first_run::key(session, scene, oa::ui::kit::Key::enter);
    OA_CHECK(entered.ask == first_run::Ask::locate && entered.index == 0);

    // Once there is one, the button adds another, and the line says where the copy goes.
    Session placed = session;
    placed.model.games[0].sources.resize(1);
    placed.model.games[0].source = 0;
    const auto found = first_run::lay_out(placed, frame, nullptr);
    const auto* adds = oa::ui::kit::control_of(found.list, first_run::locate_id);
    OA_CHECK(adds != nullptr && adds->text == "Add another…");
    OA_CHECK(count_lines(found, "Copies go to Documents › Open Annihilation") == 1);

    // The way pressed is the host's to apply, so a cancelled dialog changes nothing.
    const auto located = press(session, frame, first_run::way_control(0, How::locate));
    OA_CHECK(located.ask == first_run::Ask::choose_how);
    OA_CHECK(located.index == 0 && located.how == How::locate);
    OA_CHECK(offer.how == How::copy);

    first_run::choose_how(offer, How::locate);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!has(scene, first_run::locate_id));
    OA_CHECK(shows_line(scene, "Nothing is installed and your files are not changed."));
    OA_CHECK(!footer_of(scene).next_enabled);
    OA_CHECK(footer_of(scene).next_style == oa::ui::kit::ButtonStyle::plain);
    offer.problem = "That folder is something else.";
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "That folder is something else."));
    offer.problem.clear();
    offer.folder = "/games/totala";
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, "Plays from /games/totala"));
    OA_CHECK(footer_of(scene).next_enabled && footer_of(scene).next == "Next");
    OA_CHECK(footer_of(scene).next_style == oa::ui::kit::ButtonStyle::accent);

    // The demo's button cancels while the demo arrives.
    first_run::choose_how(offer, How::demo);
    offer.demo_downloading = true;
    offer.demo_line = "1 MB / 21 MB";
    scene = first_run::lay_out(session, frame, nullptr);
    const auto* demo = oa::ui::kit::control_of(scene.list, first_run::way_control(0, How::demo));
    OA_CHECK(demo != nullptr && demo->text == "Cancel download");
    OA_CHECK(shows_line(scene, "1 MB / 21 MB"));
    OA_CHECK(!footer_of(scene).next_enabled);
    offer.demo_downloading = false;
    offer.demo_line.clear();
    offer.demo_ready = true;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(footer_of(scene).next_enabled);

    // A walk that only copies has no ways, only the places.
    offer.ways = false;
    first_run::choose_how(offer, How::copy);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!has(scene, first_run::way_control(0, How::locate)));
    OA_CHECK(has(scene, first_run::locate_id));
}

/// Two games: each is ticked by its card, shows its ways while it is, and
/// Next waits for every ticked game and no other.
void check_two_games() {
    namespace first_run = oa::ui::first_run;
    using first_run::How;
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    const char* tokens[] = {"totala", "kingdoms"};
    for (std::size_t game = 0; game < session.model.games.size(); ++game) {
        auto& offer = session.model.games[game];
        offer.token = tokens[game];
        offer.name = tokens[game];
        offer.offered = true;
        offer.ways = true;
        offer.demo_offered = true;
    }
    auto& first = session.model.games[0];
    auto& second = session.model.games[1];
    const auto frame = first_run::setup_frame(1920, 1080, 100, true);
    auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.title_text == "Choose Your Games");
    OA_CHECK(has(scene, first_run::tick_id) && has(scene, first_run::tick_id + 1));
    OA_CHECK(!has(scene, first_run::way_control(0, How::locate)));
    OA_CHECK(!footer_of(scene).next_enabled);
    OA_CHECK(footer_of(scene).step_name == "THE GAMES");
    // Nothing is copied yet, so nothing says where copies go.
    OA_CHECK(count_lines(scene, "Copies go to") == 0);

    // A press on the second game's card ticks it alone.
    const auto ticked = press(session, frame, first_run::tick_id + 1);
    OA_CHECK(ticked.ask == first_run::Ask::tick_game && ticked.index == 1);
    OA_CHECK(second.ticked && second.how == How::locate && !first.ticked);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!has(scene, first_run::way_control(0, How::locate)));
    const auto* way = oa::ui::kit::control_of(scene.list, first_run::way_control(1, How::locate));
    OA_CHECK(way != nullptr && way->name == "first-run.game.kingdoms.locate");
    OA_CHECK(!footer_of(scene).next_enabled);
    const auto pressed = press(session, frame, first_run::way_control(1, How::copy));
    OA_CHECK(pressed.index == 1 && pressed.how == How::copy);

    // Located, it can go on alone; ticking the first game holds Next again.
    second.folder = "/games/kingdoms";
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(footer_of(scene).next_enabled && footer_of(scene).next == "Next");
    OA_CHECK(count_lines(scene, "Copies go to") == 0);
    std::ignore = press(session, frame, first_run::tick_id);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(first.ticked && !footer_of(scene).next_enabled);

    // Places found to copy from are what a tick chooses first, and each row
    // stands for its own game's place.
    first_run::tick(first, false);
    OA_CHECK(first.how == How::not_now);
    first.sources.resize(2);
    first.sources[0].title = "one";
    first.sources[1].title = "two";
    std::ignore = press(session, frame, first_run::tick_id);
    OA_CHECK(first.how == How::copy);
    std::ignore = press(session, frame, first_run::source_id + 1);
    OA_CHECK(first.source == 1 && second.source == -1);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(footer_of(scene).next_enabled && footer_of(scene).next == "Copy the game");

    // Unticking a game is the one way to leave it out.
    OA_CHECK(!has(scene, first_run::way_control(0, How::not_now)));
    std::ignore = press(session, frame, first_run::tick_id);
    OA_CHECK(!first.ticked && first_run::games_ready(session.model));

    // The second game is copied from a place of its own, as the first is.
    first_run::choose_how(second, How::copy);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(has(scene, first_run::second_locate_id) && !footer_of(scene).next_enabled);
    second.sources.resize(1);
    second.source = 0;
    second.sources[0].bytes = 1'000'000'000;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(footer_of(scene).next_enabled && footer_of(scene).next == "Copy the game");
    OA_CHECK(count_lines(scene, "Copies go to") == 1);

    // The button on a game's card asks for a place, and leaves the game ticked.
    const auto more = press(session, frame, first_run::second_locate_id);
    OA_CHECK(more.ask == first_run::Ask::locate && more.index == 1);
    OA_CHECK(second.ticked);

    // Two copies are named as two, with their whole size once.
    first_run::choose_how(first, How::copy);
    first.source = 1;
    first.sources[1].bytes = 1'040'000'000;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(footer_of(scene).next_enabled && footer_of(scene).next == "Copy the games");
    OA_CHECK(count_lines(scene, "Copies go to") == 1);
    OA_CHECK(shows_line(scene, "Copies go to Documents › Open Annihilation · 2.04 GB in all"));
}

/// Returns what the line beside Next says.
///
/// @param scene the layout
/// @return the words; empty when the line is not there
std::string missing_of(const oa::ui::first_run::Scene& scene) {
    const auto* line = oa::ui::kit::control_of(scene.list, oa::ui::first_run::missing_id);
    if (line == nullptr)
        return {};
    OA_CHECK(!line->enabled && !line->focusable);
    // In the footer, between the quiet button and Back.
    const auto* skip = oa::ui::kit::control_of(scene.list, oa::ui::first_run::skip_id);
    const auto* back = oa::ui::kit::control_of(scene.list, oa::ui::first_run::back_id);
    OA_CHECK(skip != nullptr && back != nullptr);
    if (skip != nullptr && back != nullptr) {
        OA_CHECK(line->rect.x > skip->rect.x + skip->rect.width);
        OA_CHECK(line->rect.x + line->rect.width < back->rect.x);
    }
    return line->text;
}

/// Finds how a way to set a game up is drawn.
///
/// @param scene the layout
/// @param id the way's control
/// @return its radio; null when it is no radio
const oa::ui::kit::RadioLook*
way_radio(const oa::ui::first_run::Scene& scene, oa::ui::kit::ControlId id) {
    for (const oa::ui::kit::Item& item : scene.list.items)
        if (item.control == id)
            return std::get_if<oa::ui::kit::RadioLook>(&item.look);
    return nullptr;
}

/// Wherever Next takes no press, a line beside it says what to do; where it
/// does, there is none. A ticked game's Locate… is not marked before a folder
/// is found, and a game's tick is a square box.
void check_next_says_why() {
    namespace first_run = oa::ui::first_run;
    using first_run::How;
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    const char* names[] = {"Total Annihilation", "Total Annihilation: Kingdoms"};
    for (std::size_t game = 0; game < session.model.games.size(); ++game) {
        auto& offer = session.model.games[game];
        offer.token = game == 0 ? "totala" : "kingdoms";
        offer.name = names[game];
        offer.offered = true;
        offer.ways = true;
        offer.demo_offered = true;
    }
    auto& first = session.model.games[0];
    const auto frame = first_run::setup_frame(1920, 1080, 100, true);
    const auto says = [&] {
        const auto scene = first_run::lay_out(session, frame, nullptr);
        const std::string line = missing_of(scene);
        // The line and an enabled Next never stand together.
        OA_CHECK(footer_of(scene).next_enabled == line.empty());
        return line;
    };
    OA_CHECK(says() == "Tick a game to go on.");
    auto scene = first_run::lay_out(session, frame, nullptr);
    std::size_t boxes = 0;
    for (const oa::ui::kit::Item& item : scene.list.items)
        if (const auto* card = std::get_if<oa::ui::kit::ChoiceCardLook>(&item.look))
            boxes += card->box ? 1U : 0U;
    OA_CHECK(boxes == 2);

    std::ignore = press(session, frame, first_run::tick_id);
    OA_CHECK(says() == "Press Locate… to find Total Annihilation.");
    const auto locate = first_run::way_control(0, How::locate);
    scene = first_run::lay_out(session, frame, nullptr);
    const auto* way = way_radio(scene, locate);
    OA_CHECK(way != nullptr && !way->on);
    first.folder = "/games/totala";
    OA_CHECK(says().empty());
    scene = first_run::lay_out(session, frame, nullptr);
    way = way_radio(scene, locate);
    OA_CHECK(way != nullptr && way->on);

    first_run::choose_how(first, How::copy);
    OA_CHECK(says() == "Press Choose where to copy from… to find Total Annihilation.");
    first_run::choose_how(first, How::demo);
    OA_CHECK(says() == "Press Play the demo to get the demo of Total Annihilation.");
    // A demo that arrives has a plain button that cancels it, not a choice made.
    first.demo_downloading = true;
    OA_CHECK(says() == "Wait for the demo of Total Annihilation to download.");
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(has(scene, first_run::way_control(0, How::demo)));
    OA_CHECK(way_radio(scene, first_run::way_control(0, How::demo)) == nullptr);
    first.demo_downloading = false;
    first.demo_ready = true;
    OA_CHECK(says().empty());

    session.model.step = Step::copying;
    OA_CHECK(says() == "The copy is starting.");
    session.model.copy.hashing = true;
    OA_CHECK(says() == "Wait for the check of the copy.");
    // The check cannot be paused, so Pause takes no press while it runs.
    session.model.copy.running = true;
    OA_CHECK(says() == "Wait for the check of the copy.");
    session.model.copy.hashing = false;
    OA_CHECK(says().empty());

    session.model.step = Step::language;
    Card pack = named_card("eo", "Esperanto");
    pack.kind = CardKind::pack;
    pack.pack = PackState::downloading;
    session.model.cards.push_back(std::move(pack));
    first_run::bind(session);
    OA_CHECK(says() == "Wait for the language to download, or cancel it.");
}

/// The check a demo waits for stands over the game step: its buttons alone
/// take a press, each answers by its place, Return presses the marked one,
/// Escape cancels, and its code stands in a title's size.
void check_person_check() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    auto& offer = offer_one_game(session, "Locate Total Annihilation Game Files");
    offer.ways = true;
    offer.demo_offered = true;
    offer.demo_downloading = true;
    first_run::choose_how(offer, first_run::How::demo);
    kit::Question question;
    question.title = "Downloads";
    kit::QuestionPart code;
    code.kind = kit::PartKind::code;
    code.text = "HXQ7-4KP2";
    question.parts.push_back(code);
    question.buttons.push_back({.caption = "Cancel", .id = "cancel"});
    question.buttons.push_back({.caption = "Open the check", .accent = true, .id = "open"});
    question.cancel_button = 0;
    question.marked = 1;
    session.model.check = question;
    for (const auto& [width, height] : {std::pair{640, 480}, std::pair{1920, 1080}}) {
        const auto frame = first_run::setup_frame(width, height, 100, true);
        const auto scene = first_run::lay_out(session, frame, nullptr);
        OA_CHECK(scene.code_text == "HXQ7-4KP2" && scene.code.width > 0);
        OA_CHECK(!has(scene, first_run::next_id) && !has(scene, first_run::missing_id));
        const auto* open = kit::control_of(scene.list, first_run::check_id + 1);
        OA_CHECK(open != nullptr && open->name == "first-run.game.check.open");
        const auto* text = kit::control_of(scene.list, first_run::check_code_id);
        OA_CHECK(text != nullptr && !text->enabled && text->text == "HXQ7-4KP2");
        OA_CHECK(
            (scene.list.tab_order ==
             std::vector<kit::ControlId>{first_run::check_id, first_run::check_id + 1})
        );
        const auto pressed = press(session, frame, first_run::check_id + 1);
        OA_CHECK(pressed.ask == Ask::answer_check && pressed.index == 1);
        session.focus_ready = false;
        first_run::ensure_focus(session, scene.list);
        OA_CHECK(kit::focus_ring_visible(session.interaction));
        OA_CHECK(session.interaction.focused == first_run::check_id);
        const auto cancelled = first_run::key(session, scene, kit::Key::space);
        OA_CHECK(cancelled.ask == Ask::answer_check && cancelled.index == 0);
        std::ignore = first_run::key(session, scene, kit::Key::tab);
        for (auto ignored : {kit::Key::escape, kit::Key::yes, kit::Key::no, kit::Key::info}) {
            OA_CHECK(first_run::key(session, scene, ignored).ask == Ask::none);
            OA_CHECK(session.interaction.focused == first_run::check_id + 1);
        }
        std::ignore = first_run::key(session, scene, kit::Key::up);
        OA_CHECK(session.interaction.focused == first_run::check_id);
        std::ignore = first_run::key(session, scene, kit::Key::right);
        const auto entered = first_run::key(session, scene, kit::Key::enter);
        OA_CHECK(entered.ask == Ask::answer_check && entered.index == 1);
    }
    // Answered, the step is there again.
    session.model.check.reset();
    const auto frame = first_run::setup_frame(640, 480, 100, true);
    const auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(has(scene, first_run::next_id) && scene.code_text.empty());
}

/// After a game played from its own folder the menu shows the setup's last
/// two steps, under the setup's title and count, and nothing to go back to.
void check_located_walk() {
    namespace first_run = oa::ui::first_run;
    const auto online = first_run::step_place(Step::online, Walk::located);
    OA_CHECK(online.index == 3 && online.count == 4 && online.name == "ONLINE");
    const auto buttons = first_run::step_place(Step::buttons, Walk::located);
    OA_CHECK(buttons.index == 4 && buttons.count == 4);
    OA_CHECK(!first_run::step_before(Step::online, Walk::located));
    OA_CHECK(first_run::step_after(Step::online, Walk::located) == Step::buttons);
    Session session;
    session.model.step = Step::online;
    session.model.walk = Walk::located;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    const auto footer = footer_of(first_run::lay_out(session, frame, nullptr));
    OA_CHECK(footer.page == "Setup" && !footer.back_enabled && footer.next_enabled);
}

/// On a phone the language step's lines end above the footer, and the cards
/// beside the middle one show their names alone.
void check_phone_language() {
    namespace kit = oa::ui::kit;
    Session session;
    for (const char* tag : {"en", "de", "es", "fr", "it"})
        session.model.cards.push_back(named_card(tag, tag));
    oa::ui::first_run::bind(session);
    const auto frame = oa::ui::first_run::setup_frame(852 * 3, 393 * 3, 300, true);
    const auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    const int32_t footer_top =
        frame.area.height - kit::compact_metrics.edge - kit::compact_metrics.footer_height - 1;
    bool carousel = false;
    for (const kit::Item& item : scene.list.items) {
        if (const auto* look = std::get_if<kit::CarouselLook>(&item.look)) {
            carousel = true;
            OA_CHECK(look->side_names_only);
        }
        if (item.role == kit::Role::text)
            OA_CHECK(item.rect.y + item.rect.height <= footer_top);
    }
    OA_CHECK(carousel);

    // A pack that downloads adds its state, a bar and Cancel download under the
    // cards, which then give up height.
    Card pack = named_card("eo", "Esperanto");
    pack.kind = CardKind::pack;
    pack.pack = PackState::downloading;
    pack.progress_done = 400;
    pack.progress_whole = 1000;
    pack.progress_done_text = "0.5 MB";
    pack.progress_size_text = "1.2 MB";
    Session busy = session;
    busy.model.cards.push_back(std::move(pack));
    oa::ui::first_run::bind(busy);
    busy.carousel.selected = static_cast<int32_t>(busy.model.cards.size()) - 1;
    kit::carousel_settle(busy.carousel);
    const auto crowded = oa::ui::first_run::lay_out(busy, frame, nullptr);
    const kit::Control* cancel = kit::control_of(crowded.list, oa::ui::first_run::cancel_id);
    OA_CHECK(cancel != nullptr);
    if (cancel != nullptr) {
        OA_CHECK(cancel->rect.y >= crowded.carousel.y + crowded.carousel.height);
        OA_CHECK(cancel->rect.y + cancel->rect.height <= footer_top);
    }
    const kit::Control* missing = kit::control_of(crowded.list, oa::ui::first_run::missing_id);
    OA_CHECK(missing != nullptr);
    for (const kit::Item& item : crowded.list.items)
        if (item.role == kit::Role::text && missing != nullptr &&
            !kit::wholly_in(item.rect, missing->rect))
            OA_CHECK(item.rect.y + item.rect.height <= footer_top);

    const auto wide = oa::ui::first_run::lay_out(
        session, oa::ui::first_run::setup_frame(1920, 1080, 100, true), nullptr
    );
    for (const kit::Item& item : wide.list.items)
        if (const auto* look = std::get_if<kit::CarouselLook>(&item.look))
            OA_CHECK(!look->side_names_only);
}

/// An install counts two steps, has no Back on the first, and its Cancel and
/// Escape leave.
void check_install_walk() {
    namespace first_run = oa::ui::first_run;
    const auto game = first_run::step_place(Step::game, Walk::install);
    OA_CHECK(game.index == 1 && game.count == 2 && game.name == "THE GAME");
    const auto copying = first_run::step_place(Step::copying, Walk::install);
    OA_CHECK(copying.index == 2 && copying.count == 2 && copying.name == "COPYING");
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::install;
    session.model.leave = Leave::cancel;
    auto& offer = offer_one_game(session, "Locate Total Annihilation Game Files");
    offer.ways = true;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    const auto scene = first_run::lay_out(session, frame, nullptr);
    const auto footer = footer_of(scene);
    OA_CHECK(footer.skip == "Cancel" && footer.page == "Setup");
    OA_CHECK(!footer.back_enabled);
    OA_CHECK(press(session, frame, first_run::skip_id).ask == first_run::Ask::quit);
    OA_CHECK(first_run::key(session, scene, oa::ui::kit::Key::escape).ask == first_run::Ask::quit);
}

/// The welcome, which every game shows over its menu, has three numbered
/// steps, the language first, and nothing before that to go back to.
void check_welcome_walk() {
    namespace first_run = oa::ui::first_run;
    const std::array steps{Step::language, Step::online, Step::buttons};
    for (std::size_t at = 0; at < steps.size(); ++at) {
        const auto place = first_run::step_place(steps[at], Walk::welcome);
        OA_CHECK(place.index == static_cast<int32_t>(at) + 1 && place.count == 3);
    }
    OA_CHECK(
        std::string(oa::platform::kingdoms().first_run_preference) != first_run::preference_key
    );

    Session session;
    session.model.walk = Walk::welcome;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    const auto first = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!footer_of(first).back_enabled);
    first_run::ensure_focus(session, first.list);
    OA_CHECK(first_run::key(session, first, oa::ui::kit::Key::escape).ask == Ask::none);
    session.model.step = Step::online;
    OA_CHECK(footer_of(first_run::lay_out(session, frame, nullptr)).back_enabled);
}

/// A welcome finished in one game is finished in the other, and SHOW AGAIN
/// asks in both.
void one_answer_counts_in_both_games() {
    namespace first_run = oa::ui::first_run;
    for (const std::string_view key :
         {first_run::preference_key, oa::platform::kingdoms().first_run_preference}) {
        std::map<std::string, std::string> values;
        OA_CHECK(!first_run::welcome_done(values));
        values[std::string(key)] = "later";
        OA_CHECK(!first_run::welcome_done(values));
        values[std::string(key)] = " done\n";
        OA_CHECK(first_run::welcome_done(values));
        values["another"] = "kept";
        first_run::forget_welcome(values);
        OA_CHECK(!first_run::welcome_done(values));
        OA_CHECK(values.size() == 1);
    }
}

/// The last step's footer is the one of the steps before: the same row, the way
/// out at its left and the way on at its right. It ends before a button that
/// stands in the menu's bottom corner, and the cards keep clear of both.
void check_last_footer() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    kit::Frame frame;
    frame.area = {0, 0, 960, 540};
    frame.scale_percent = 100;
    kit::SetupChromeLook look;
    look.width = 960;
    look.height = 540;
    const kit::SetupButtons before = kit::setup_buttons(nullptr, look);
    const auto rect_of = [](const first_run::Scene& scene, kit::ControlId id) {
        const kit::Control* control = kit::control_of(scene.list, id);
        OA_CHECK(control != nullptr);
        return control != nullptr ? control->rect : kit::Rect{};
    };
    const auto top =
        first_run::lay_out(buttons_session({840, 16, 48, 48}, {900, 16, 48, 48}), frame, nullptr);
    const kit::Rect skip = rect_of(top, first_run::skip_id);
    const kit::Rect back = rect_of(top, first_run::back_id);
    const kit::Rect start = rect_of(top, first_run::start_id);
    OA_CHECK(skip.x == before.skip.x && skip.y == before.skip.y);
    OA_CHECK(back.y == before.back.y && start.y == before.next.y);
    OA_CHECK(start.x + start.width == before.next.x + before.next.width);
    OA_CHECK(back.x + back.width < start.x);

    // Kingdoms' menu has the two buttons at its bottom right.
    const kit::Rect library{840, 480, 48, 48};
    const kit::Rect settings{900, 480, 48, 48};
    const auto low = first_run::lay_out(buttons_session(library, settings), frame, nullptr);
    for (const kit::ControlId id : {first_run::skip_id, first_run::back_id, first_run::start_id}) {
        const kit::Rect rect = rect_of(low, id);
        OA_CHECK(rect.y == before.next.y);
        OA_CHECK(rect.x + rect.width < library.x);
    }
    for (const kit::Rect& card : {low.coach_library, low.coach_settings}) {
        OA_CHECK(kit::wholly_in(card, frame.area));
        OA_CHECK(card.y + card.height <= before.next.y);
    }
    OA_CHECK(!meets(low.coach_library, low.coach_settings));

    // Return on the way out presses it, and does not finish the step.
    Session leaving = buttons_session(library, settings);
    leaving.model.leave = first_run::Leave::quit;
    leaving.interaction.focused = first_run::skip_id;
    leaving.interaction.focus_shown = true;
    OA_CHECK(first_run::key(leaving, low, kit::Key::enter).ask == Ask::quit);
}

/// The walks' steps, in order.
void check_walk_order() {
    using oa::ui::first_run::step_after;
    using oa::ui::first_run::step_before;
    OA_CHECK(step_after(Step::language, Walk::welcome) == Step::online);
    OA_CHECK(step_before(Step::online, Walk::welcome) == Step::language);
    OA_CHECK(step_after(Step::language, Walk::setup) == Step::game);
    OA_CHECK(step_after(Step::game, Walk::setup) == Step::copying);
    OA_CHECK(step_before(Step::online, Walk::setup) == Step::copying);
    OA_CHECK(!step_before(Step::game, Walk::install));
    OA_CHECK(!step_after(Step::copying, Walk::install));
    // A step the walk does not have has no neighbours.
    OA_CHECK(!step_before(Step::game, Walk::welcome));
    OA_CHECK(!step_after(Step::game, Walk::welcome));
}

/// The setup's frame on a canvas: its own scale at Auto, in the room the
/// safe insets leave, and the player's Interface size as it is.
void check_canvas_frame() {
    using oa::ui::first_run::setup_frame;
    oa::ui::kit::Viewport canvas;
    canvas.width = 1920;
    canvas.height = 1080;
    canvas.scale_percent = 100;
    OA_CHECK(setup_frame(canvas, oa::ui::kit::auto_with_fraction_percent).scale_percent == 200);
    OA_CHECK(setup_frame(canvas, 100).scale_percent == 100);
    canvas.height = 720;
    canvas.width = 1280;
    OA_CHECK(setup_frame(canvas, oa::ui::kit::auto_with_fraction_percent).scale_percent == 133);
    OA_CHECK(setup_frame(canvas, 0).scale_percent == 100);
    canvas.safe.left = 100;
    canvas.safe.top = 40;
    const auto inset = setup_frame(canvas, 100);
    OA_CHECK(inset.area.width == 1180 && inset.area.height == 680);
}

/// The game step's places scroll between the title and the button under them, and
/// follow the place chosen or focused.
void check_source_list_scrolls() {
    namespace kit = oa::ui::kit;
    namespace first_run = oa::ui::first_run;
    const kit::Frame frame = first_run::setup_frame(640, 480, 100, true);
    Session session;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    session.model.step = Step::game;
    auto& offer = offer_one_game(session, "Locate Total Annihilation Game Files");
    for (int32_t index = 0; index < 5; ++index) {
        oa::ui::first_run::GameSource source;
        source.title = "setup_total_annihilation_" + std::to_string(index) + ".exe";
        source.detail = "~/Downloads";
        source.mark = oa::ui::first_run::SourceMark::gog;
        source.bytes = 1'040'000'000;
        source.chips = {{"Total Annihilation 3.1c", true}, {"Campaign", true}, {"Music", true}};
        offer.sources.push_back(std::move(source));
    }
    offer.source = 4;
    first_run::Scene scene = first_run::lay_out(session, frame, nullptr);
    first_run::ensure_focus(session, scene.list);
    scene = first_run::lay_out(session, frame, nullptr);
    const kit::ScrollArea& area = scene.list_scroll;
    OA_CHECK(area.limit > 0);
    OA_CHECK(area.offset == area.limit);
    const kit::Control* chosen = kit::control_of(scene.list, first_run::source_id + 4);
    const kit::Control* top = kit::control_of(scene.list, first_run::source_id);
    const kit::Control* locate = kit::control_of(scene.list, first_run::locate_id);
    OA_CHECK(chosen != nullptr && top != nullptr && locate != nullptr);
    if (chosen == nullptr || top == nullptr || locate == nullptr)
        return;
    OA_CHECK(kit::wholly_in(chosen->rect, chosen->clip));
    OA_CHECK(!kit::wholly_in(top->rect, top->clip));
    OA_CHECK(locate->rect.y >= area.view.y + area.view.height);
    // A press where the first place lies out of view does not reach it.
    const kit::Point hidden{top->rect.x + 40, top->rect.y + 2};
    OA_CHECK(!kit::contains(top->clip, hidden));
    OA_CHECK(kit::hit(scene.list, hidden) != first_run::source_id);

    // Up four times chooses the first place, and the list follows it.
    for (int32_t step = 0; step < 4; ++step) {
        std::ignore = first_run::key(session, scene, kit::Key::up);
        scene = first_run::lay_out(session, frame, nullptr);
    }
    OA_CHECK(offer.source == 0);
    OA_CHECK(scene.list_scroll.offset == 0);
    const kit::Control* first_place = kit::control_of(scene.list, first_run::source_id);
    OA_CHECK(first_place != nullptr && kit::wholly_in(first_place->rect, first_place->clip));

    // End scrolls to the last place and holds; choosing a place follows again.
    std::ignore = first_run::key(session, scene, kit::Key::end);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(session.source_list.held);
    OA_CHECK(scene.list_scroll.offset == scene.list_scroll.limit);
    std::ignore = first_run::key(session, scene, kit::Key::down);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(offer.source == 1);
    OA_CHECK(!session.source_list.held);
    const kit::Control* second = kit::control_of(scene.list, first_run::source_id + 1);
    OA_CHECK(second != nullptr && kit::wholly_in(second->rect, second->clip));
    OA_CHECK(session.interaction.focused == first_run::source_id + 1);

    // Following moves the list no more than it must: a place already in
    // view leaves it where it is.
    offer.source = 4;
    std::ignore = first_run::key(session, scene, kit::Key::end);
    scene = first_run::lay_out(session, frame, nullptr);
    const int32_t at_end = scene.list_scroll.offset;
    OA_CHECK(at_end == scene.list_scroll.limit);
    std::ignore = first_run::key(session, scene, kit::Key::up);
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(offer.source == 3);
    OA_CHECK(scene.list_scroll.offset == at_end);
}
} // namespace

/// The question a changed install asks over the copying step: it names
/// each archive with both sizes, only its buttons take the keys and the
/// pointer, Choose another place has the focus and goes back to the game
/// step, as Escape does, and the walk's Quit or Skip leaves.
void check_changed_question() {
    oa::ui::kit::Frame frame;
    frame.area = {0, 0, 960, 540};
    frame.size_class = oa::ui::kit::SizeClass::regular;
    Session session;
    session.model.walk = Walk::setup;
    session.model.leave = Leave::quit;
    session.model.step = Step::copying;
    session.model.copy.from = "TotalA";
    session.model.copy.whole = 1000;
    oa::ui::first_run::CopyBundle base;
    base.name = "Total Annihilation 3.1c";
    base.whole = 1000;
    session.model.copy.bundles.push_back(base);
    session.model.copy.changed = {
        {"rev31.gp3", "Total Annihilation 3.1c", 5481300, 5481280},
        {"ccdata.ccx", "Core Contingency", 25871600, 25871597},
    };

    const oa::ui::kit::Question question =
        oa::ui::first_run::changed_question(session.model, oa::ui::kit::SizeClass::regular);
    OA_CHECK(question.title == "Your Total Annihilation has been changed");
    OA_CHECK(question.paragraphs.size() == 4);
    OA_CHECK(
        question.paragraphs.size() == 4 &&
        question.paragraphs[1].text ==
            "rev31.gp3, from Total Annihilation 3.1c, is 5481300 bytes. It should be 5481280." &&
        question.paragraphs[2].text ==
            "ccdata.ccx, from Core Contingency, is 25871600 bytes. It should be 25871597."
    );
    OA_CHECK(question.buttons.size() == 2);
    OA_CHECK(question.buttons.size() == 2 && question.buttons[0].caption == "Choose another place");
    OA_CHECK(question.buttons.size() == 2 && question.buttons[0].accent);
    OA_CHECK(question.buttons.size() == 2 && question.buttons[1].caption == "Quit");
    OA_CHECK(!oa::ui::kit::place_question(question, nullptr).cut);
    // Another game's copy asks in its own words.
    Model other = session.model;
    other.copy.changed_title = "Your Kingdoms has been changed";
    other.copy.changed_reason = "Why";
    other.copy.changed_advice = "What now";
    const oa::ui::kit::Question asked =
        oa::ui::first_run::changed_question(other, oa::ui::kit::SizeClass::regular);
    OA_CHECK(asked.title == "Your Kingdoms has been changed" && asked.paragraphs.size() == 4);
    OA_CHECK(asked.paragraphs.front().text == "Why" && asked.paragraphs.back().text == "What now");

    oa::ui::first_run::Scene scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.over_from > 0);
    OA_CHECK(scene.question.width == oa::ui::kit::regular_metrics.notice_width);
    OA_CHECK(oa::ui::kit::wholly_in(scene.question, {0, 0, frame.area.width, frame.area.height}));
    // The step's own controls are left out while the question shows.
    OA_CHECK(oa::ui::kit::control_of(scene.list, oa::ui::first_run::next_id) == nullptr);
    OA_CHECK(oa::ui::kit::control_of(scene.list, oa::ui::first_run::skip_id) == nullptr);
    const oa::ui::kit::Control* choose =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::changed_choose_id);
    const oa::ui::kit::Control* leave =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::changed_leave_id);
    const oa::ui::kit::Control* text =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::changed_text_id);
    OA_CHECK(choose != nullptr && leave != nullptr && text != nullptr);
    if (choose == nullptr || leave == nullptr || text == nullptr)
        return;
    OA_CHECK(choose->name == "first-run.copying.changed.choose");
    OA_CHECK(leave->name == "first-run.copying.changed.leave");
    OA_CHECK(text->text.find("ccdata.ccx, from Core Contingency") != std::string::npos);
    OA_CHECK(oa::ui::kit::wholly_in(choose->rect, scene.question));
    OA_CHECK(oa::ui::kit::wholly_in(leave->rect, scene.question));
    OA_CHECK(choose->rect.x < leave->rect.x);
    bool opens = false;
    for (const oa::ui::kit::Item& item : scene.question_list.items)
        opens = opens || item.text.starts_with("Some of its files are not the size");
    OA_CHECK(opens);

    oa::ui::first_run::ensure_focus(session, scene.list);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::changed_choose_id);
    OA_CHECK(
        oa::ui::first_run::key(session, scene, oa::ui::kit::Key::enter).ask == Ask::cancel_copy
    );
    OA_CHECK(oa::ui::kit::focus_ring_visible(session.interaction));
    OA_CHECK(oa::ui::first_run::key(session, scene, oa::ui::kit::Key::escape).ask == Ask::none);
    std::ignore = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::left);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::changed_leave_id);
    OA_CHECK(oa::ui::first_run::key(session, scene, oa::ui::kit::Key::space).ask == Ask::quit);
    std::ignore = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::down);
    std::ignore = oa::ui::first_run::key(session, scene, oa::ui::kit::Key::tab);
    OA_CHECK(session.interaction.focused == oa::ui::first_run::changed_leave_id);
    OA_CHECK(oa::ui::first_run::key(session, scene, oa::ui::kit::Key::enter).ask == Ask::quit);

    const oa::ui::kit::Point on_leave{
        leave->rect.x + leave->rect.width / 2, leave->rect.y + leave->rect.height / 2
    };
    std::ignore = oa::ui::first_run::pointer(
        session, scene, oa::ui::first_run::PointerKind::down, on_leave, 0
    );
    OA_CHECK(
        oa::ui::first_run::pointer(session, scene, oa::ui::first_run::PointerKind::up, on_leave, 0)
            .ask == Ask::quit
    );
    // A press beside the question, where the step's Next was, does nothing.
    const oa::ui::kit::Point beside{frame.area.width - 20, frame.area.height - 20};
    std::ignore =
        oa::ui::first_run::pointer(session, scene, oa::ui::first_run::PointerKind::down, beside, 0);
    OA_CHECK(
        oa::ui::first_run::pointer(session, scene, oa::ui::first_run::PointerKind::up, beside, 0)
            .ask == Ask::none
    );

    session.model.leave = Leave::skip;
    scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    const oa::ui::kit::Control* skip =
        oa::ui::kit::control_of(scene.list, oa::ui::first_run::changed_leave_id);
    OA_CHECK(skip != nullptr && skip->text == "Skip");
    session.interaction.focused = oa::ui::first_run::changed_leave_id;
    // Return presses Skip only while the ring shows.
    session.interaction.focus_shown = true;
    OA_CHECK(oa::ui::first_run::key(session, scene, oa::ui::kit::Key::enter).ask == Ask::skip);

    // Past changed_files_shown archives, one fewer is named and the rest
    // are counted.
    Model many = session.model;
    for (int32_t index = 0; index < 6; ++index)
        many.copy.changed.push_back({"tactics1.hpi", "Battle Tactics", 9, 8});
    const oa::ui::kit::Question long_list =
        oa::ui::first_run::changed_question(many, oa::ui::kit::SizeClass::compact);
    const std::size_t named = oa::ui::first_run::changed_files_shown - 1;
    OA_CHECK(long_list.paragraphs.size() == named + 3);
    OA_CHECK(
        long_list.paragraphs.size() == named + 3 &&
        long_list.paragraphs[named + 1].text == "And 3 more; the log has them all."
    );

    // Without changed archives the step is its own again.
    session.model.copy.changed.clear();
    scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.over_from == 0);
    OA_CHECK(oa::ui::kit::control_of(scene.list, oa::ui::first_run::changed_choose_id) == nullptr);
    OA_CHECK(oa::ui::kit::control_of(scene.list, oa::ui::first_run::next_id) != nullptr);
}

namespace {

/// Lays a step out and places the focus, as both hosts do after every change.
///
/// @param[in,out] session the session
/// @param frame the room
/// @return the scene
oa::ui::first_run::Scene shown_step(Session& session, const oa::ui::kit::Frame& frame) {
    auto scene = oa::ui::first_run::lay_out(session, frame, nullptr);
    oa::ui::first_run::ensure_focus(session, scene.list);
    return scene;
}

/// Presses a key on the step as it is laid out now.
///
/// @param[in,out] session the session
/// @param frame the room
/// @param pressed the key
/// @return what the setup asked
Ask press_key(Session& session, const oa::ui::kit::Frame& frame, oa::ui::kit::Key pressed) {
    const auto scene = shown_step(session, frame);
    return oa::ui::first_run::key(session, scene, pressed).ask;
}

/// Shows another step, as a host does.
///
/// @param[in,out] session the session
/// @param step the step
void go_to(Session& session, Step step) {
    session.model.step = step;
    session.focus_ready = false;
}

/// Tells whether the ring is drawn round a control that takes a press.
///
/// @param session the session
/// @param frame the room
/// @return true when the player sees where the keys are
bool focus_is_seen(Session& session, const oa::ui::kit::Frame& frame) {
    const auto scene = shown_step(session, frame);
    const auto* focused = oa::ui::kit::control_of(scene.list, session.interaction.focused);
    return oa::ui::kit::focus_ring_visible(session.interaction) && focused != nullptr &&
           focused->enabled;
}

/// Two languages, English in use and chosen.
///
/// @return the session
Session two_languages() {
    Session session;
    session.model.cards.resize(2);
    session.model.cards[0].tag = "en";
    session.model.cards[0].own_name = "English";
    session.model.cards[0].current = true;
    session.model.cards[1].tag = "de";
    session.model.cards[1].own_name = "Deutsch";
    oa::ui::first_run::bind(session);
    return session;
}

/// The welcome gone through by keyboard: every step opened by a key shows its
/// ring at once, on the first choice or the button that goes on, and Return
/// there does what the button says.
void the_welcome_is_walked_by_keys() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    for (const int32_t percent : {100, 200}) {
        kit::Viewport canvas;
        canvas.width = 1280;
        canvas.height = 720;
        canvas.scale_percent = percent;
        const auto frame = first_run::setup_frame(canvas, percent);
        Session session = two_languages();
        std::ignore = shown_step(session, frame);
        OA_CHECK(session.interaction.focused == first_run::card_id);
        OA_CHECK(!session.interaction.focus_shown);

        // The first Tab shows where the focus is.
        OA_CHECK(press_key(session, frame, kit::Key::tab) == Ask::none);
        OA_CHECK(session.interaction.focused == first_run::card_id);
        OA_CHECK(focus_is_seen(session, frame));
        // Return goes on with the language in use, and chooses another one.
        // It keeps the ring, so the next key goes on from there.
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::advance);
        OA_CHECK(press_key(session, frame, kit::Key::right) == Ask::none);
        OA_CHECK(session.carousel.selected == 1);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::pick);
        OA_CHECK(session.interaction.focused == first_run::card_id + 1);
        OA_CHECK(focus_is_seen(session, frame));
        for (int32_t tabs = 0; tabs < 8 && session.interaction.focused != first_run::next_id;
             ++tabs) {
            OA_CHECK(press_key(session, frame, kit::Key::tab) == Ask::none);
            OA_CHECK(focus_is_seen(session, frame));
        }
        OA_CHECK(session.interaction.focused == first_run::next_id);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::advance);

        go_to(session, Step::online);
        OA_CHECK(focus_is_seen(session, frame));
        OA_CHECK(session.interaction.focused == first_run::on_id);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::advance);
        // Down chooses the second. Return on the one left behind chooses it again.
        OA_CHECK(press_key(session, frame, kit::Key::down) == Ask::choose_off);
        OA_CHECK(session.interaction.focused == first_run::off_id && !session.model.online_on);
        OA_CHECK(focus_is_seen(session, frame));
        OA_CHECK(press_key(session, frame, kit::Key::back_tab) == Ask::none);
        OA_CHECK(session.interaction.focused == first_run::on_id);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::choose_on);
        OA_CHECK(session.model.online_on && focus_is_seen(session, frame));
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::advance);

        go_to(session, Step::buttons);
        OA_CHECK(focus_is_seen(session, frame));
        OA_CHECK(session.interaction.focused == first_run::start_id);
        OA_CHECK(press_key(session, frame, kit::Key::back_tab) == Ask::none);
        OA_CHECK(session.interaction.focused == first_run::back_id);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::back);
        go_to(session, Step::buttons);
        OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::advance);
    }

    // A step opened with the pointer waits for a key before it shows a ring.
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    Session clicked = two_languages();
    std::ignore = press_key(clicked, frame, kit::Key::tab);
    const auto scene = shown_step(clicked, frame);
    const auto* next = kit::control_of(scene.list, first_run::next_id);
    OA_CHECK(next != nullptr);
    if (next == nullptr)
        return;
    const kit::Point at{next->rect.x + 4, next->rect.y + 4};
    std::ignore = first_run::pointer(clicked, scene, first_run::PointerKind::down, at, 0);
    OA_CHECK(
        first_run::pointer(clicked, scene, first_run::PointerKind::up, at, 0).ask == Ask::advance
    );
    go_to(clicked, Step::online);
    std::ignore = shown_step(clicked, frame);
    OA_CHECK(!clicked.interaction.focus_shown);
}

/// Tab goes round every step twice and never stops on what is switched off:
/// Back on a walk's first step, Next while something is missing.
void tab_passes_over_what_is_off() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);

    const struct {
        Step step;
        Walk walk;
        kit::ControlId off; ///< a control that is on the step and takes no press
    } steps[] = {
        {Step::language, Walk::welcome, first_run::back_id},
        {Step::game, Walk::setup, first_run::next_id},
        {Step::game, Walk::install, first_run::back_id},
        {Step::copying, Walk::setup, first_run::back_id},
        {Step::online, Walk::located, first_run::back_id},
    };

    for (const auto& on : steps) {
        Session session = two_languages();
        session.model.step = on.step;
        session.model.walk = on.walk;
        session.model.games[0].offered = true;
        session.model.games[0].ways = true;
        session.model.copy.running = true;
        for (const kit::Key way : {kit::Key::tab, kit::Key::back_tab}) {
            const auto scene = shown_step(session, frame);
            const auto* off = kit::control_of(scene.list, on.off);
            OA_CHECK(off != nullptr && !off->enabled);
            for (std::size_t stop = 0; stop < 2 * scene.list.tab_order.size(); ++stop) {
                std::ignore = press_key(session, frame, way);
                OA_CHECK(session.interaction.focused != on.off);
                OA_CHECK(focus_is_seen(session, frame));
            }
        }
    }
}

/// A control switched off under the focus gives the focus to what the step
/// does next: Cancel download while a pack arrives, and the card again after.
void the_focus_leaves_what_is_switched_off() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    Session session = two_languages();
    session.model.cards[1].kind = CardKind::pack;
    session.model.cards[1].pack = PackState::ready;
    OA_CHECK(press_key(session, frame, kit::Key::right) == Ask::none);
    OA_CHECK(session.carousel.selected == 1);
    OA_CHECK(press_key(session, frame, kit::Key::enter) == Ask::pick);
    session.model.cards[1].pack = PackState::downloading;
    OA_CHECK(focus_is_seen(session, frame));
    OA_CHECK(session.interaction.focused == first_run::cancel_id);
    session.model.cards[1].kind = CardKind::installed;
    OA_CHECK(focus_is_seen(session, frame));
    OA_CHECK(session.interaction.focused == first_run::card_id + 1);
}

/// Fonts whose every letter is wider than an estimate takes it for.
///
/// @return the fonts
oa::ui::kit::Fonts wide_fonts() {
    constexpr uint16_t kWide = 14;
    constexpr uint16_t kTall = 8;
    oa::ui::kit::Fonts fonts;
    for (auto* font : {&fonts.regular, &fonts.small}) {
        font->font.nominal_height = kTall;
        for (auto& glyph : font->font.glyphs)
            glyph = oa::formats::fnt::Glyph{
                kWide,
                kTall,
                0,
                0,
                std::vector<uint8_t>(std::size_t{kWide} * kTall, 1),
                std::vector<uint8_t>(std::size_t{kWide} * kTall, 1)
            };
    }
    return fonts;
}

/// The footer's controls, which take the press and carry the focus ring, are
/// where the chrome draws its buttons in the game's own fonts.
void the_footer_is_pressed_where_it_is_drawn() {
    namespace first_run = oa::ui::first_run;
    namespace kit = oa::ui::kit;
    const kit::Fonts fonts = wide_fonts();
    for (const auto& [width, height, percent] :
         {std::tuple{1280, 720, 200}, std::tuple{1280, 720, 100}, std::tuple{1920, 1080, 200}}) {
        kit::Viewport canvas;
        canvas.width = width;
        canvas.height = height;
        canvas.scale_percent = percent;
        const auto frame = first_run::setup_frame(canvas, percent);
        for (const Step step : {Step::language, Step::online}) {
            Session session = two_languages();
            session.model.step = step;
            const auto scene = first_run::lay_out(session, frame, &fonts);
            const kit::SetupButtons drawn = kit::setup_buttons(&fonts, footer_of(scene));
            OA_CHECK(drawn.back.width > kit::setup_buttons(nullptr, footer_of(scene)).back.width);
            const std::pair<kit::ControlId, kit::Rect> buttons[] = {
                {first_run::skip_id, drawn.skip},
                {first_run::back_id, drawn.back},
                {first_run::next_id, drawn.next},
            };
            for (const auto& [id, rect] : buttons) {
                const auto* control = kit::control_of(scene.list, id);
                OA_CHECK(
                    control != nullptr && control->rect.x == rect.x && control->rect.y == rect.y &&
                    control->rect.width == rect.width && control->rect.height == rect.height
                );
            }
        }
    }
}

/// While the list of languages is read, the line under the cards says so. It
/// says that the list could not be read only once that is known.
void check_catalogue_note() {
    namespace first_run = oa::ui::first_run;
    OA_CHECK(first_run::catalogue_note(true, false, true) == CatalogueNote::reading);
    OA_CHECK(first_run::catalogue_note(true, false, false) == CatalogueNote::unread);
    OA_CHECK(first_run::catalogue_note(true, true, true) == CatalogueNote::none);
    OA_CHECK(first_run::catalogue_note(false, false, true) == CatalogueNote::downloads_off);
    OA_CHECK(!first_run::packs_offline(CatalogueNote::none));
    OA_CHECK(!first_run::packs_offline(CatalogueNote::reading));
    OA_CHECK(first_run::packs_offline(CatalogueNote::unread));
    OA_CHECK(first_run::packs_offline(CatalogueNote::downloads_off));

    Session session;
    session.model.step = Step::language;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    constexpr std::string_view unread =
        "The catalogue could not be read, so language packs stay offline.";
    constexpr std::string_view reading = "Reading the list of languages…";
    session.model.catalogue = CatalogueNote::reading;
    auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, reading) && !shows_line(scene, unread));
    session.model.catalogue = CatalogueNote::unread;
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(!shows_line(scene, reading) && shows_line(scene, unread));
}

/// The copying step names the game copied and where it goes, and a copy that
/// could not be made says why and leads back to the places.
void check_copy_of_a_game() {
    namespace first_run = oa::ui::first_run;
    Session session;
    session.model.step = Step::copying;
    session.model.walk = Walk::setup;
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    OA_CHECK(
        first_run::lay_out(session, frame, nullptr).title_text == "Copying Total Annihilation"
    );
    auto& copy = session.model.copy;
    copy.title = "Copying Total Annihilation: Kingdoms";
    copy.destination = "To Documents › Open Annihilation › Kingdoms";
    copy.from = "total_annihilation_kingdoms_2.0.0.4.dmg";
    copy.running = true;
    auto scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(scene.title_text == "Copying Total Annihilation: Kingdoms");
    OA_CHECK(shows_line(scene, "To Documents › Open Annihilation › Kingdoms"));
    OA_CHECK(!first_run::copy_failed(copy) && footer_of(scene).next == "Pause");
    // The game is copied, so the step does not say that nothing is installed.
    OA_CHECK(shows_line(
        scene,
        "From total_annihilation_kingdoms_2.0.0.4.dmg… OA copies the game once. The installation "
        "is left as it is."
    ));

    copy.running = false;
    copy.verdict = "This is not the recognised GOG release of Kingdoms.";
    OA_CHECK(first_run::copy_failed(copy));
    scene = first_run::lay_out(session, frame, nullptr);
    OA_CHECK(shows_line(scene, copy.verdict));
    OA_CHECK(footer_of(scene).next == "Choose another place" && footer_of(scene).next_enabled);
    OA_CHECK(press(session, frame, first_run::next_id).ask == first_run::Ask::cancel_copy);

    // A reason longer than the column takes the lines it needs.
    copy.verdict = "There is not enough free space to copy the game into Open Annihilation. Free "
                   "some space and start the game again.";
    scene = first_run::lay_out(session, frame, nullptr);
    std::string reason;
    for (const oa::ui::kit::Item& item : scene.list.items) {
        if (item.role != oa::ui::kit::Role::text ||
            copy.verdict.find(item.text) == std::string::npos)
            continue;
        OA_CHECK(oa::ui::kit::estimated_width(item.text) <= item.rect.width);
        reason += (reason.empty() ? "" : " ") + item.text;
    }
    OA_CHECK(reason == copy.verdict);
    copy.checked = true;
    OA_CHECK(!first_run::copy_failed(copy));
}

/// A place's row says what it is, with its size and each part's: a disk image
/// is not a folder, and a folder is named by its path.
void check_place_names() {
    namespace first_run = oa::ui::first_run;
    Session session;
    session.model.step = Step::game;
    session.model.walk = Walk::install;
    auto& offer = offer_one_game(session, "Locate Total Annihilation: Kingdoms Game Files");
    offer.sources.resize(1);
    offer.source = 0;
    first_run::choose_how(offer, first_run::How::copy);
    const auto frame = first_run::setup_frame(1280, 720, 100, true);
    const auto hint = [&](first_run::SourceMark mark) {
        offer.sources[0].mark = mark;
        const auto scene = first_run::lay_out(session, frame, nullptr);
        for (const auto& item : scene.list.items)
            if (const auto* card = std::get_if<oa::ui::kit::ChoiceCardLook>(&item.look))
                return card->hint;
        return std::string{};
    };
    OA_CHECK(hint(first_run::SourceMark::folder) == "Folder");
    OA_CHECK(hint(first_run::SourceMark::app) == "Application");
    offer.sources[0].title = "kingdoms.dmg";
    offer.sources[0].detail = "~/Downloads";
    offer.sources[0].bytes = 1'000'000'000;
    offer.sources[0].chips = {
        {.name = "Movies", .bytes = 390'000'000}, {.name = "Music", .bytes = 80'000'000}
    };
    OA_CHECK(hint(first_run::SourceMark::disc) == "Disk image · ~/Downloads · 1 GB");
    OA_CHECK(
        shows_line(first_run::lay_out(session, frame, nullptr), "Movies 390 MB · Music 80 MB")
    );
    OA_CHECK(hint(first_run::SourceMark::folder) == "Folder · 1 GB");
    OA_CHECK(shows_line(first_run::lay_out(session, frame, nullptr), "~/Downloads"));
    // More parts than a line holds go on under it, each beside its size.
    offer.sources[0].chips.assign(12, {.name = "Battle Tactics", .bytes = 195'000'000});
    int32_t lines = 0;
    const auto crowded = first_run::lay_out(session, frame, nullptr);
    for (const oa::ui::kit::Item& item : crowded.list.items) {
        if (item.text.find("Battle") == std::string::npos &&
            item.text.find("195") == std::string::npos)
            continue;
        ++lines;
        OA_CHECK(item.text.starts_with("Battle Tactics 195 MB"));
        OA_CHECK(item.text.ends_with("Battle Tactics 195 MB"));
    }
    OA_CHECK(lines > 1);
}

} // namespace

int main() {
    check_gate();
    check_coaches(oa::ui::kit::SizeClass::compact, 800, 500, false);
    check_coaches(oa::ui::kit::SizeClass::regular, 1024, 640, false);
    check_coaches(oa::ui::kit::SizeClass::large, 1280, 720, false);
    check_coaches(oa::ui::kit::SizeClass::large, 1280, 720, true);
    check_keys();
    the_welcome_is_walked_by_keys();
    tab_passes_over_what_is_off();
    the_focus_leaves_what_is_switched_off();
    the_footer_is_pressed_where_it_is_drawn();
    tab_leaves_the_language_cards();
    check_wrap_click_and_buttons();
    check_lookup();
    check_leave_word();
    check_copying_layout();
    the_copy_stands_still();
    a_copy_says_which_of_two_it_is();
    check_centred_language();
    check_game_column();
    check_language_floor_and_note();
    the_language_cards_agree();
    check_online_well();
    check_box_follows_choice();
    check_brand();
    check_setup_scale();
    check_copy_list_scrolls();
    check_one_game_ways();
    check_two_games();
    check_next_says_why();
    check_person_check();
    check_located_walk();
    check_phone_language();
    check_install_walk();
    check_welcome_walk();
    one_answer_counts_in_both_games();
    check_last_footer();
    check_walk_order();
    check_canvas_frame();
    check_source_list_scrolls();
    check_changed_question();
    check_catalogue_note();
    check_copy_of_a_game();
    check_place_names();
    return oa::test::check_exit_status();
}
