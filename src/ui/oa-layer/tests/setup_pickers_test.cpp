// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The layer's setup buttons and the two pickers they open, over a made-up
// game that reports a setup (GameSurface::setup_shown) and an engine that
// gives the two feeds: the Mutators button and a seat's brain button each
// open their picker, USE THESE hands the set to set_mutators and USE THIS
// hands the seat's choice to set_brain; a game that reports no setup has no
// button, and a place without a positive size draws none. No object of a
// game's runtime is linked.

#include "oa/app/content/updates.hpp"
#include "oa/app/package_install/origin.hpp"
#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/engine_settings/challenge.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/library/uninstall.hpp"
#include "oa/ui/library/update_question.hpp"
#include "oa/ui/mutator_picker/model.hpp"
#include "oa/ui/mutator_picker/prompts.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/key_use.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace oa::app;
using oa::ui::oa_layer::OaLayer;
namespace brains = oa::ui::brain_picker;
namespace mutators = oa::ui::mutator_picker;
namespace kit = oa::ui::kit;

/// The seat the made-up setup has, by the game's number.
constexpr int32_t kSeat = 2;

/// One choice USE THIS handed.
struct BrainSet {
    int32_t slot{};          ///< the seat
    brains::Choice choice{}; ///< the choice
    bool every{};            ///< for every computer seat
};

/// What the made-up game shows and what was handed to it.
struct World {
    std::vector<LayerSound> sounds{};
    bool setup{true};                                  ///< a setup shows
    SetupShown shown{};                                ///< the setup it reports
    std::vector<mutators::Chosen> chosen{};            ///< the set the setup starts with
    std::vector<std::vector<mutators::Chosen>> sets{}; ///< each set USE THESE handed
    std::vector<BrainSet> brains{};                    ///< each choice USE THIS handed
    MutatorPickerFeed mutator_feed{};                  ///< where the mutator picker reads
    BrainPickerFeed brain_feed{};                      ///< where the brain picker reads
    int mutator_lists{};                               ///< lists the mutator feed built
    int brain_lists{};                                 ///< lists the brain feed built
};

/// Returns the world a record's context is.
///
/// @param context the context
/// @return the world
World& world_of(void* context) {
    return *static_cast<World*>(context);
}

/// Returns a world whose setup has a Mutators button and one seat with a
/// brain button, and whose feeds list one installed mutator and one brain.
///
/// @param[out] world the world; the feeds point at it
void fill(World& world) {
    world.shown.kind = mutators::Setup::skirmish;
    world.shown.host = true;
    world.shown.mutators_button = {40, 60, 120, 24};
    SetupSeat seat;
    seat.slot = kSeat;
    seat.name = "Seat 3";
    seat.button = {40, 120, 160, 24};
    seat.choice.brain = "steady";
    seat.choice.level = "normal";
    world.shown.seats = {seat};
    mutators::Chosen on;
    on.id = "double-metal";
    world.chosen = {on};

    world.mutator_feed.context = &world;
    world.mutator_feed.inputs = [](void* context, mutators::Setup) {
        ++world_of(context).mutator_lists;
        mutators::Inputs inputs;
        mutators::Mutator one;
        one.id = "double-metal";
        one.name = "Double metal";
        one.installed = true;
        inputs.mutators.push_back(std::move(one));
        return inputs;
    };
    world.brain_feed.context = &world;
    world.brain_feed.brains = [](void* context) {
        ++world_of(context).brain_lists;
        std::vector<brains::Brain> listed;
        brains::Brain built_in;
        built_in.name = "Built-in player";
        listed.push_back(std::move(built_in));
        brains::Brain steady;
        steady.id = "steady";
        steady.name = "Steady";
        steady.levels.push_back({"normal", "Normal", {}});
        listed.push_back(std::move(steady));
        return listed;
    };
}

/// Returns the game: a front end screen with a 640 by 480 picture and the
/// setup members.
///
/// @param world what it answers from
/// @return the record
GameSurface game_of(World& world) {
    GameSurface game;
    game.context = &world;
    game.play_sound = [](void* context, LayerSound sound) {
        world_of(context).sounds.push_back(sound);
    };
    game.place = [](void*) { return GamePlace::front_end; };
    game.screen = [](void*) { return ScreenId{7}; };
    game.front_picture_size = [](void*) { return FrontPictureSize{640, 480}; };
    game.setup_shown = [](void* context, SetupShown& shown) {
        World& world = world_of(context);
        if (!world.setup)
            return false;
        shown = world.shown;
        return true;
    };
    game.chosen_mutators = [](void* context) { return world_of(context).chosen; };
    game.set_mutators = [](void* context, std::vector<mutators::Chosen> set) {
        world_of(context).sets.push_back(std::move(set));
    };
    game.set_brain = [](void* context, int32_t slot, const brains::Choice& choice, bool every) {
        world_of(context).brains.push_back({slot, choice, every});
    };
    return game;
}

/// Returns the engine: the two feeds and nothing else.
///
/// @param world what holds the feeds
/// @return the record
EngineServices engine_of(World& world) {
    EngineServices engine;
    engine.context = &world;
    engine.mutator_picker_feed = &world.mutator_feed;
    engine.brain_picker_feed = &world.brain_feed;
    return engine;
}

/// Returns the control of a name a layer lists.
///
/// @param layer the layer
/// @param name the control's name
/// @return the control; nothing when it lists none
std::optional<AutomationControl> listed(const OaLayer& layer, std::string_view name) {
    std::vector<AutomationControl> controls;
    layer.automation_controls(controls);
    for (const AutomationControl& control : controls)
        if (control.name == name)
            return control;
    return std::nullopt;
}

/// Presses the left button on a point and lets it go there.
///
/// @param layer the layer
/// @param x the column
/// @param y the row
void click_at(OaLayer& layer, float x, float y) {
    ScreenInput input;
    input.button = 1;
    input.clicks = 1;
    input.x = x;
    input.y = y;
    for (const ScreenInputKind kind :
         {ScreenInputKind::pointer_move,
          ScreenInputKind::pointer_down,
          ScreenInputKind::pointer_up}) {
        input.kind = kind;
        std::ignore = layer.take_input(input);
    }
}

/// Presses the middle of a control the layer lists.
///
/// @param layer the layer
/// @param name the control's name
/// @return false when the layer lists no such control
bool click(OaLayer& layer, std::string_view name) {
    const std::optional<AutomationControl> control = listed(layer, name);
    if (!control)
        return false;
    click_at(
        layer,
        static_cast<float>(control->x) + static_cast<float>(control->width) / 2.0F,
        static_cast<float>(control->y) + static_cast<float>(control->height) / 2.0F
    );
    return true;
}

/// Opens a question on the layer and checks the actual ring and the button
/// delivered to the host, both immediately and after a walk.
void check_answers(OaLayer& layer, const kit::Question& question, int32_t next) {
    using oa::ui::oa_layer::QuestionScreen;
    const auto press = [&](uint32_t code) {
        ScreenInput input;
        input.key = code;
        input.kind = ScreenInputKind::key_down;
        OA_CHECK(layer.take_input(input));
        input.kind = ScreenInputKind::key_up;
        std::ignore = layer.take_input(input);
    };
    for (const auto key : {SDLK_SPACE, SDLK_RETURN, SDLK_TAB}) {
        const bool walk = key == SDLK_TAB;
        int32_t answered = -1;
        QuestionScreen::Host host;
        host.answer = [&](int32_t button) {
            answered = button;
            return true;
        };
        auto opened = std::make_unique<QuestionScreen>(
            layer, layer.view().game_screen, question, std::move(host)
        );
        auto* prompt = opened.get();
        const auto before = layer.sounds_played();
        layer.push(std::move(opened));
        OA_CHECK(layer.sounds_played() == before + 1);
        const auto marked = [&](int32_t button) {
            const auto* screen = layer.top();
            if (screen == nullptr || answered != -1)
                return false;
            const auto shown = screen->display_list();
            const auto* control = kit::control_of(shown, button);
            return control && screen->interaction().focused == button &&
                   std::ranges::any_of(shown.items, [&](const kit::Item& item) {
                       return item.role == kit::Role::focus_ring &&
                              item.rect.x == control->rect.x && item.rect.y == control->rect.y;
                   });
        };
        OA_CHECK(marked(0));
        if (walk) {
            press(SDLK_TAB);
            OA_CHECK(marked(next));
            for (const auto ignored : {SDLK_Q, SDLK_Y, SDLK_N, SDLK_ESCAPE}) {
                press(ignored);
                OA_CHECK(marked(next));
            }
            press(SDLK_LEFT);
            OA_CHECK(marked(0));
            press(SDLK_RIGHT);
            OA_CHECK(marked(next));
            press(SDLK_UP);
            OA_CHECK(marked(0));
            press(SDLK_DOWN);
            OA_CHECK(marked(next));
        }
        if (key == SDLK_RETURN) {
            press(SDLK_TAB);
            OA_CHECK(marked(next));
            if (layer.top() != prompt)
                return;
            prompt->question() = question;
            prompt->question().marked = next;
            prompt->question().pointer_hid_ring = true;
            prompt->changed();
            OA_CHECK(marked(0));
        }
        OA_CHECK(layer.sounds_played() == before + 1);
        press(walk ? SDLK_RETURN : key);
        OA_CHECK(layer.sounds_played() == before + 2);
        OA_CHECK(answered == (walk ? next : 0));
        OA_CHECK(layer.top() == nullptr);
        if (layer.top() != nullptr)
            layer.close(layer.top());
    }
}

/// The shared questions of the Library, the pickers and Downloads, with
/// each game's colours. Only the layer's screen handles the keys.
void check_questions() {
    namespace library = oa::ui::library;
    namespace settings = oa::ui::engine_settings;
    World world;
    fill(world);
    world.setup = false;
    library::Library shelf;
    library::Entry entry;
    entry.id.key = "ridge";
    entry.shown_name = "Ridge";
    library::KeyUseResult used;
    used.layout.key = "ridge-keys";
    mutators::Picker picker;
    picker.asking = mutators::TurnOff{"far-shot", {"long-range"}};
    const mutators::Failed failed[]{{"Far shot", "Missing"}};
    const std::string names[]{"Far shot"};
    const mutators::Differs differs[]{{"Guest", "Far shot", "1", "2", ""}};
    for (const auto* tones : {&kit::olive_tones, &kit::parchment_tones}) {
        GameSurface game = game_of(world);
        game.tones = tones;
        OaLayer layer(game, engine_of(world));
        check_answers(layer, library::uninstall_question(entry, "Mods/ridge"), 1);
        check_answers(
            layer, library::uninstall_notice(entry, library::UninstallStep::switch_off_first), 0
        );
        check_answers(
            layer, library::uninstall_notice(entry, library::UninstallStep::language_first), 0
        );
        check_answers(
            layer, library::uninstall_failed_notice("Ridge", library::UninstallProblem::busy), 0
        );
        check_answers(layer, oa::ui::oa_layer::key_use_notice(shelf, used), 1);
        check_answers(layer, library::get_with_question(shelf, entry), 1);
        check_answers(layer, library::delete_replays_question(shelf, true), 1);
        check_answers(layer, library::update_prompt({.title = "Update Ridge"}), 1);
        check_answers(layer, library::switch_off_question(), 1);
        check_answers(layer, library::switch_refused_note("Folder in use"), 0);
        check_answers(layer, library::expansion_off_question(shelf), 1);
        check_answers(layer, library::roll_back_question("Ridge", "2", "1", true), 1);
        check_answers(layer, mutators::turn_off_question(picker), 1);
        check_answers(layer, mutators::start_without_question(failed), 1);
        check_answers(layer, mutators::forget_set_question(names), 1);
        check_answers(layer, mutators::get_mutators_question({"Far shot", 1, 1, 500, ""}), 0);
        check_answers(layer, mutators::get_mutators_question({"Far shot", 1, 1, 0, "Stopped"}), 1);
        check_answers(layer, mutators::did_not_start_question(differs), 0);
        check_answers(layer, settings::challenge_question({}), 1);
    }
}

/// The Mutators button stands where the game put it, opens the mutator
/// picker on the setup's set, and USE THESE hands the set to the game.
void check_mutators_button() {
    World world;
    fill(world);
    OaLayer layer(game_of(world), engine_of(world));
    OA_CHECK(!listed(layer, "oa.mutators"));
    layer.tick();
    const std::optional<AutomationControl> button = listed(layer, "oa.mutators");
    OA_CHECK(button && button->x == 40 && button->y == 60);
    OA_CHECK(button && button->width == 120 && button->height == 24);
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);

    // It is read against the room's stone: words of the regular size on a
    // filled face, behind the mark. The brain button on a seat's row keeps its look.
    int filled = 0;
    int plain = 0;
    const auto* buttons = layer.find("setup-buttons");
    OA_CHECK(buttons != nullptr);
    if (buttons == nullptr)
        return;
    for (const kit::Item& item : buttons->display_list().items) {
        const auto* look = std::get_if<kit::ButtonLook>(&item.look);
        if (look == nullptr)
            continue;
        if (look->style == kit::ButtonStyle::filled) {
            OA_CHECK(look->oa_mark && look->font == kit::FontRole::regular);
            OA_CHECK(look->caption == "Mutators");
            ++filled;
        } else
            plain += look->style == kit::ButtonStyle::plain;
    }
    OA_CHECK(filled == 1 && plain == 1);

    OA_CHECK(click(layer, "oa.mutators"));
    OA_CHECK(layer.find(mutators::screen_name) != nullptr);
    OA_CHECK(world.mutator_lists == 1);
    OA_CHECK(world.sets.empty());

    click_at(layer, 0, 0);
    OA_CHECK(world.sounds == std::vector{LayerSound::open});
    OA_CHECK(click(layer, "oa.mutators.use"));
    OA_CHECK((world.sounds == std::vector{LayerSound::open, LayerSound::accept}));
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);
    OA_CHECK(world.sets.size() == 1);
    OA_CHECK(world.sets.size() == 1 && world.sets[0].size() == 1);
    OA_CHECK(
        world.sets.size() == 1 && world.sets[0].size() == 1 && world.sets[0][0].id == "double-metal"
    );
    OA_CHECK(world.brains.empty());

    // CANCEL hands nothing.
    OA_CHECK(click(layer, "oa.mutators"));
    OA_CHECK(layer.find(mutators::screen_name) != nullptr);
    OA_CHECK(click(layer, "oa.mutators.cancel"));
    OA_CHECK(
        (world.sounds ==
         std::vector{LayerSound::open, LayerSound::accept, LayerSound::open, LayerSound::cancel})
    );
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);
    OA_CHECK(world.sets.size() == 1);
}

/// A seat's brain button stands where the game put it, opens the brain
/// picker on the seat's choice, and USE THIS hands the choice to the game
/// for that seat.
void check_brain_button() {
    World world;
    fill(world);
    OaLayer layer(game_of(world), engine_of(world));
    layer.tick();
    const std::optional<AutomationControl> button = listed(layer, "oa.brain.2");
    OA_CHECK(button && button->x == 40 && button->y == 120);
    OA_CHECK(button && button->width == 160 && button->height == 24);

    OA_CHECK(click(layer, "oa.brain.2"));
    OA_CHECK(layer.find(brains::screen_name) != nullptr);
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);
    OA_CHECK(world.brain_lists == 1);

    OA_CHECK(click(layer, "oa.brains.use"));
    OA_CHECK((world.sounds == std::vector{LayerSound::open, LayerSound::accept}));
    OA_CHECK(layer.find(brains::screen_name) == nullptr);
    OA_CHECK(world.brains.size() == 1);
    OA_CHECK(world.brains.size() == 1 && world.brains[0].slot == kSeat);
    OA_CHECK(world.brains.size() == 1 && world.brains[0].choice.brain == "steady");
    OA_CHECK(world.brains.size() == 1 && world.brains[0].choice.level == "normal");
    OA_CHECK(world.brains.size() == 1 && !world.brains[0].every);
    OA_CHECK(world.sets.empty());
}

/// A game that reports no setup has no button and opens no picker; a place
/// without a positive size draws no button; the buttons go when the setup
/// does.
void check_no_button() {
    World world;
    fill(world);
    GameSurface silent = game_of(world);
    silent.setup_shown = nullptr;
    OaLayer none(silent, engine_of(world));
    none.tick();
    OA_CHECK(!listed(none, "oa.mutators") && !listed(none, "oa.brain.2"));
    click_at(none, 100.0F, 72.0F);
    click_at(none, 120.0F, 132.0F);
    OA_CHECK(none.find(mutators::screen_name) == nullptr);
    OA_CHECK(none.find(brains::screen_name) == nullptr);
    OA_CHECK(world.mutator_lists == 0 && world.brain_lists == 0);

    // The same presses over a setup that has the buttons open a picker.
    OaLayer layer(game_of(world), engine_of(world));
    layer.tick();
    click_at(layer, 100.0F, 72.0F);
    OA_CHECK(layer.find(mutators::screen_name) != nullptr);
    OA_CHECK(click(layer, "oa.mutators.cancel"));

    // A place of no width is a button that is not drawn, and a press there
    // opens nothing. The seat keeps its own.
    world.shown.mutators_button.width = 0;
    layer.tick();
    OA_CHECK(!listed(layer, "oa.mutators") && listed(layer, "oa.brain.2"));
    click_at(layer, 100.0F, 72.0F);
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);
    world.shown.seats[0].button.height = -4;
    layer.tick();
    OA_CHECK(!listed(layer, "oa.mutators") && !listed(layer, "oa.brain.2"));
    click_at(layer, 120.0F, 132.0F);
    OA_CHECK(layer.find(brains::screen_name) == nullptr);

    // The buttons come back with their places, and go with the setup.
    world.shown.mutators_button.width = 120;
    world.shown.seats[0].button.height = 24;
    layer.tick();
    OA_CHECK(listed(layer, "oa.mutators") && listed(layer, "oa.brain.2"));
    world.setup = false;
    layer.tick();
    OA_CHECK(!listed(layer, "oa.mutators") && !listed(layer, "oa.brain.2"));
}

/// A game that draws the buttons itself leaves the layer their presses and no picture.
void check_drawn_buttons() {
    World world;
    fill(world);
    OaLayer layer(game_of(world), engine_of(world));
    layer.tick();
    const auto pictures = [&] {
        const auto* buttons = layer.find("setup-buttons");
        return buttons == nullptr ? std::size_t{} : buttons->display_list().items.size();
    };
    OA_CHECK(pictures() == 1 + world.shown.seats.size());
    world.shown.buttons_drawn = true;
    layer.tick();
    OA_CHECK(pictures() == 0);
    const auto button = listed(layer, "oa.mutators");
    OA_CHECK(button && button->x == 40 && button->y == 60 && button->width == 120);
    // The game lights the button the pointer is on, and sees it held.
    using oa::ui::oa_layer::setup_button_pointed;
    const auto pointer = [&](ScreenInputKind kind, float x, float y) {
        ScreenInput input{};
        input.kind = kind;
        input.button = kind == ScreenInputKind::pointer_move ? 0 : 1;
        input.x = x;
        input.y = y;
        std::ignore = layer.take_input(input);
        return setup_button_pointed(layer);
    };
    OA_CHECK(setup_button_pointed(layer).control.empty());
    const auto over = pointer(ScreenInputKind::pointer_move, 100.0F, 72.0F);
    OA_CHECK(over.control == "mutators" && !over.held);
    const auto held = pointer(ScreenInputKind::pointer_down, 100.0F, 72.0F);
    OA_CHECK(held.control == "mutators" && held.held);
    OA_CHECK(pointer(ScreenInputKind::pointer_move, 5.0F, 5.0F).control.empty());
    OA_CHECK(pointer(ScreenInputKind::pointer_up, 5.0F, 5.0F).control.empty());
    OA_CHECK(pointer(ScreenInputKind::pointer_move, 100.0F, 132.0F).control == "brain.2");
    click_at(layer, 100.0F, 72.0F);
    OA_CHECK(layer.find(mutators::screen_name) != nullptr);
    OA_CHECK(setup_button_pointed(layer).control.empty());
    OA_CHECK(click(layer, "oa.mutators.cancel"));
    click_at(layer, 120.0F, 132.0F);
    OA_CHECK(layer.find(brains::screen_name) != nullptr);
}

/// A mutator that its record, or for an older install its catalogue, lists for
/// another game is not offered. One that names no game is offered in both.
void check_mutator_games() {
    const auto user = oa::test::make_scratch_directory("oa-mutator-games");
    const auto place = [&](const std::string& id, std::vector<std::string> games) {
        const auto folder = user / "Mutators" / id;
        std::filesystem::create_directories(folder);
        std::ofstream(folder / "oamut.yaml")
            << "oamut: 1\nid: \"" << id << "\"\nname: \"" << id
            << "\"\nversion: \"1\"\nauthor:\n  name: \"Ada\"\ntags: [\"economy\"]\n"
               "works-with: [\"*\"]\nlayers: [\"units\"]\n";
        std::ofstream(folder / "mutator.lua") << "return {}\n";
        package_install::Origin origin;
        origin.kind = package_install::OriginKind::catalogue;
        origin.registry = "fixture-core";
        origin.catalogue_id = id;
        origin.release = 1;
        origin.sha256.emplace();
        origin.installed = "2026-12-31";
        origin.supported_games = std::move(games);
        // A record's lines end in LF alone on every system.
        std::ofstream(folder / package_install::origin_file_name, std::ios::binary)
            << package_install::origin_text(origin);
    };
    place("castles", {"kingdoms"});
    place("every", {});
    place("old-castles", {});
    place("tanks", {"totala"});
    // One opened from its file, which only its SHA-256 ties to the catalogue.
    place("opened", {});
    package_install::Origin opened;
    opened.kind = package_install::OriginKind::file;
    opened.sha256.emplace().fill(7);
    opened.installed = "2026-12-31";
    std::ofstream(
        user / "Mutators" / "opened" / package_install::origin_file_name, std::ios::binary
    ) << package_install::origin_text(opened);

    content::RegistryView view;
    view.registry.descriptor.id = "fixture-core";
    auto catalogue = std::make_shared<oa::data::catalogue::Catalogue>();
    for (const std::string id : {"every", "old-castles", "opened"}) {
        oa::data::catalogue::Package package;
        package.kind = oa::data::catalogue::Kind::oamut;
        package.id = id;
        if (id == "opened")
            package.sha256.fill(7);
        if (id != "every")
            package.supported_games = {"kingdoms"};
        catalogue->packages.push_back(std::move(package));
    }
    view.catalogue = catalogue;
    content::Snapshot snapshot;
    snapshot.registries.push_back(std::move(view));

    using Names = std::vector<std::string>;
    const auto offered = [&](std::string_view game) {
        oa::ui::oa_layer::MutatorListHold hold;
        oa::ui::oa_layer::MutatorListSources sources;
        sources.folder = user / "Mutators";
        sources.game = game;
        sources.games = &snapshot;
        Names names;
        for (const auto& one : build_mutator_inputs(hold, sources).inputs.mutators)
            names.push_back(one.id);
        return names;
    };
    OA_CHECK((offered("totala") == Names{"every", "tanks"}));
    OA_CHECK((offered("kingdoms") == Names{"castles", "every", "old-castles", "opened"}));

    // The Library's rows come from the same three places.
    for (auto& package : content::list_installed(user)) {
        content::name_mutator_games(package, snapshot);
        const bool castles = package.key != "every" && package.key != "tanks";
        OA_CHECK(
            package.supported_games == (castles                  ? Names{"kingdoms"}
                                        : package.key == "tanks" ? Names{"totala"}
                                                                 : Names{})
        );
    }
}

/// Without a feed the buttons show and open nothing.
void check_no_feed() {
    World world;
    fill(world);
    OaLayer layer(game_of(world), EngineServices{});
    layer.tick();
    OA_CHECK(listed(layer, "oa.mutators") && listed(layer, "oa.brain.2"));
    OA_CHECK(click(layer, "oa.mutators"));
    OA_CHECK(click(layer, "oa.brain.2"));
    OA_CHECK(layer.find(mutators::screen_name) == nullptr);
    OA_CHECK(layer.find(brains::screen_name) == nullptr);
}

} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO))
        std::fprintf(stderr, "no video: %s\n", SDL_GetError());
    check_questions();
    check_mutators_button();
    check_brain_button();
    check_no_button();
    check_drawn_buttons();
    check_no_feed();
    check_mutator_games();
    SDL_Quit();
    return oa::test::check_exit_status();
}
