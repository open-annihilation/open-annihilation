// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The OA layer's mutator and brain pickers over Kingdoms' battle rooms: the
// run's own screens, over the installed room of Play the Machine, with a mutator
// and a brain in the player's folder. Each picker is opened and used with
// pointer input. What the room holds afterwards is what Play hands to the
// match. The pad and Tab reach the buttons, and the rooms where a button must
// not stand are here too.

#include "far_shot.hpp"
#include "game_sound.hpp"
#include "loopback_address.hpp"
#include "runtime_calls.hpp"
#include "terrain.hpp"

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/kingdoms/data/mods/archive_mount.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/brain_picker/text.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/map_browser/model.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <variant>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

struct OaScreensProbe {
    /// The layer the run's screens are on.
    static oa::ui::oa_layer::OaLayer& layer(OaScreens& screens) { return *screens.layer_; }
};

} // namespace oa::kingdoms::app

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace app = oa::kingdoms::app;
namespace calls = oa::kingdoms::app::runtime_calls;
namespace setup = oa::kingdoms::ui::screens_skirmish;
namespace fs = std::filesystem;
using oa::app::AutomationControl;
using oa::ui::oa_layer::OaLayer;

constexpr std::string_view mutator_picker = oa::ui::mutator_picker::screen_name;
constexpr std::string_view brain_picker = oa::ui::brain_picker::screen_name;

void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void install_brain(const fs::path& user) {
    const auto folder = user / "Brains" / "ridge-walker";
    write(
        folder / "oabrain.yaml",
        "oabrain: 1\nid: ridge-walker\nname: \"Ridge Walker\"\nversion: \"1.0\"\nauthor:\n"
        "  name: \"Ada\"\ndescription: \"Walks.\"\ntags: [\"teaching\"]\nworks-with: [\"*\"]\n"
        "levels:\n  - id: patrol\n    name: \"Patrol\"\n    difficulty: easy\n"
        "  - id: second\n    name: \"Second\"\n    difficulty: hard\n"
        "options:\n  hold:\n    type: toggle\n    label: \"Hold\"\n    default: false\n"
        "entry: brain.lua\n"
    );
    write(folder / "brain.lua", "return {}\n");
}

/// The run with a room open, and the layer over it.
struct World {
    app::Launch launch{};
    app::Runtime runtime{quiet};
    OaLayer* layer{};

    World(const fs::path& installation, const fs::path& user) {
        runtime.store = std::make_unique<oa::AssetStore>(installation);
        runtime.store->discover(oa::kingdoms_discovery_plan());
        runtime.sound = std::make_unique<app::GameSound>();
        // The Library's packages are in the player's folder, and Kingdoms'
        // own files in another one.
        launch.user_folder = user;
        runtime.launch = &launch;
        runtime.user_folder = user / "Kingdoms";
        runtime.mutators_folder = user / "Mutators";
        // The main menu's size, which every menu keeps.
        runtime.screen.width = 640;
        runtime.screen.height = 480;
        runtime.oa_screens = std::make_unique<app::OaScreens>(runtime);
        layer = &app::OaScreensProbe::layer(*runtime.oa_screens);
    }

    /// Opens the room of Play the Machine with its one computer player.
    void open_room() {
        runtime.skirmish = std::make_unique<setup::Setup>(
            *runtime.store, *runtime.setup_battle, runtime.player_profiles, runtime.options
        );
        OA_CHECK(runtime.skirmish->open(setup::Page::room));
        // The desktop the room's own controls and the battle take input from.
        runtime.menu = std::make_shared<app::MenuInput>(
            runtime.skirmish->panel(), nullptr, nullptr, runtime.sound.get(), false, true
        );
        runtime.menu->bind_skirmish(runtime.setup_battle->rules);
        runtime.in_setup = true;
        layer->tick();
    }

    /// Presses a key or a gamepad button on the menu.
    void press(app::MenuEvent::Kind kind, int32_t code) {
        app::MenuEvent event{};
        event.kind = kind;
        event.key = code;
        std::ignore = calls::take_menu_input(runtime, event);
        if (kind == app::MenuEvent::Kind::key) {
            event.kind = app::MenuEvent::Kind::key_up;
            std::ignore = calls::take_menu_input(runtime, event);
        }
    }

    /// The control of a name the layer lists.
    std::optional<AutomationControl> find(std::string_view name) const {
        std::vector<AutomationControl> controls;
        layer->automation_controls(controls);
        for (const auto& control : controls)
            if (control.name == name)
                return control;
        return std::nullopt;
    }

    /// Clicks a control, a part of its width along.
    void click(std::string_view name, float along = 0.5F) {
        const auto control = find(name);
        if (!control) {
            std::fprintf(stderr, "no control %.*s\n", static_cast<int>(name.size()), name.data());
            OA_CHECK(control.has_value());
            return;
        }
        app::MenuEvent event{};
        event.x = control->x + static_cast<int32_t>(static_cast<float>(control->width) * along);
        event.y = control->y + control->height / 2;
        using Kind = app::MenuEvent::Kind;
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            event.kind = kind;
            std::ignore = calls::take_menu_input(runtime, event);
        }
        layer->tick();
    }
};

bool stands_at(
    const std::optional<AutomationControl>& control, int x, int y, int width, int height
) {
    return control && control->x == x && control->y == y && control->width == width &&
           control->height == height;
}

/// The Mutators button opens the picker on the installed mutators. CANCEL
/// changes nothing. USE THESE is the set the next match plays, and a set
/// that cannot be read leaves it.
void mutators_are_chosen(World& world) {
    auto& runtime = world.runtime;
    runtime.no_mutators = true;
    world.open_room();
    OA_CHECK(stands_at(world.find("oa.mutators"), 425, 247, 138, 16));
    // No brain is installed, so no seat has a choice to offer.
    OA_CHECK(!world.find("oa.brain-seat.1"));

    world.click("oa.mutators");
    OA_CHECK(world.layer->find(mutator_picker) != nullptr);
    world.click("oa.mutators.row.far-shot.switch");
    world.click("oa.mutators.cancel");
    OA_CHECK(world.layer->find(mutator_picker) == nullptr);
    OA_CHECK(runtime.mutators.empty() && runtime.no_mutators);

    world.click("oa.mutators");
    world.click("oa.mutators.row.far-shot.switch");
    world.click("oa.mutators.use");
    OA_CHECK(world.layer->find(mutator_picker) == nullptr);
    OA_CHECK(runtime.mutators.size() == 1 && !runtime.no_mutators);
    OA_CHECK(!runtime.mutators.empty() && runtime.mutators[0].manifest.id == "far-shot");
    // A campaign still plays what the launch named, which was none.
    OA_CHECK(runtime.launch_mutators && runtime.launch_mutators->none);
    OA_CHECK(runtime.launch_mutators && runtime.launch_mutators->chosen.empty());

    const auto& game = world.layer->game();
    const auto chosen = game.chosen_mutators(game.context);
    OA_CHECK(chosen.size() == 1 && chosen[0].id == "far-shot");
    game.set_mutators(game.context, {{.id = "not-installed"}});
    OA_CHECK(runtime.mutators.size() == 1);
    OA_CHECK(
        !runtime.pending.empty() &&
        runtime.pending.back().starts_with("The mutators were not changed: ")
    );
    game.set_mutators(game.context, {});
    OA_CHECK(runtime.mutators.empty());
}

/// The game draws a computer player's brain button as a closed list's arrow, between the rows
/// and the settings: a dark key with a light arrow that points down. The layer draws neither
/// button, and an empty row has none.
void the_room_draws_its_buttons(World& world) {
    auto& runtime = world.runtime;
    const auto* buttons = world.layer->find("setup-buttons");
    OA_CHECK(buttons != nullptr && buttons->display_list().items.empty());
    constexpr int32_t left = 383, top = 85, size = 17, row = 22;
    constexpr uint16_t white = 0x7fff;
    app::Frame drawn(640, 480);
    std::fill_n(drawn.pixels(), drawn.pixel_count(), white);
    OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
    const auto level = [&](int32_t x, int32_t y) {
        const auto colour = drawn.pixels()[(top + y) * drawn.stride() + left + x] & white;
        return (colour & 31) + ((colour >> 5) & 31) + ((colour >> 10) & 31);
    };
    constexpr int32_t light = 45, untouched = 93;
    std::vector<int32_t> widths;
    for (int32_t y = 0; y < size; ++y) {
        int32_t lit = 0;
        for (int32_t x = 0; x < size; ++x) {
            const bool arrow = x > 1 && x < size - 2 && y > 1 && y < size - 2;
            lit += arrow && level(x, y) > light;
            OA_CHECK(level(x, y) != untouched);
            OA_CHECK(level(x, y + row) == untouched && level(x, y - row) == untouched);
        }
        if (lit > 0)
            widths.push_back(lit);
    }
    OA_CHECK((widths == std::vector<int32_t>{9, 7, 5, 3, 1}));
    OA_CHECK(level(-1, size / 2) == untouched && level(size, size / 2) == untouched);
}

/// Tells whether words stand whole in a part of a picture: every sample of theirs, drawn
/// alone with room on all sides, is there at one place. The part may cut a few rows below.
bool stands_whole(
    app::Runtime& runtime,
    const app::Frame& drawn,
    const oa::ui::kit::Rect& part,
    std::string_view text,
    int32_t rows_below = 0
) {
    constexpr int32_t width = 640, height = 48, margin = 16, left = 1;
    app::Frame alone(width, height);
    const auto clear = alone.pixels()[0];
    oa::formats::gui::Widget words;
    auto& label = words.children.emplace_back();
    label.kind = oa::formats::gui::Kind::static_widget;
    label.x = label.y = margin;
    label.width = width - 2 * margin;
    label.height = height - 2 * margin;
    label.state_count = 1;
    label.font.name.text = "times new roman (100).gaf";
    oa::kingdoms::ui::gui::panel::caption(label, text, left);
    OA_CHECK(app::draw_controls(*runtime.store, words, alone, runtime.pictures).problem.empty());

    struct Letter {
        int32_t x{}, y{};
        uint16_t sample{};
    };

    std::vector<Letter> letters;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x)
            if (const auto sample = alone.pixels()[y * alone.stride() + x]; sample != clear)
                letters.push_back({x, y, sample});
    OA_CHECK(letters.size() > 60);
    for (int32_t down = part.y - height; down < part.y + part.height; ++down)
        for (int32_t across = part.x - width; across < part.x + part.width; ++across)
            if (std::ranges::all_of(letters, [&](const Letter& letter) {
                    const int32_t x = letter.x + across, y = letter.y + down;
                    const int32_t end = part.y + part.height;
                    return x >= part.x && x < part.x + part.width && y >= part.y &&
                           y < end + rows_below &&
                           (y >= end || drawn.pixels()[y * drawn.stride() + x] == letter.sample);
                }))
                return true;
    return false;
}

/// Tells what the room's help line says with the pointer on the first computer player's arrow.
std::string seat_hint(app::Runtime& runtime) {
    app::MenuEvent pointer{};
    pointer.kind = app::MenuEvent::Kind::move;
    pointer.x = 391;
    pointer.y = 93;
    std::ignore = calls::take_menu_input(runtime, pointer);
    const auto words = calls::room_brain_help(runtime);
    pointer.y = 300;
    std::ignore = calls::take_menu_input(runtime, pointer);
    OA_CHECK(calls::room_brain_help(runtime).empty());
    return words;
}

/// The help line names the built-in player in the language in use.
void the_hint_names_the_brain(World& world) {
    namespace words = oa::data::languages;
    words::InterfaceText catalogue;
    std::ifstream file(OA_INTERFACE_WORDS, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    OA_CHECK(!text.empty() && catalogue.add(text));
    std::vector<std::string> hints;
    for (const std::string_view tag : {"en", "de"}) {
        words::set_interface_language(&catalogue, *words::find_by_tag(tag));
        hints.push_back(seat_hint(world.runtime));
    }
    words::set_interface_language(nullptr, words::english());
    OA_CHECK(hints[0] == "Computer player: Built-in");
    OA_CHECK(!hints[1].empty() && hints[1] != hints[0]);
}

/// More maps stands centred beneath the map list and Mutators beneath the settings. The
/// carved ends of the plate under the room's help line close each of them, in every
/// language, with no word cut, and the picture around them stays. The one the pointer is on is
/// brighter, and its words move while it is held.
void the_plates_stand_in_the_frame(World& world) {
    auto& runtime = world.runtime;
    app::Frame room(640, 480);
    OA_CHECK(
        app::draw_panel(*runtime.store, runtime.skirmish->panel(), room, runtime.pictures).empty()
    );
    constexpr int32_t maps = 325, mutators = 425, width = 138, height = 16, end = 15;
    constexpr int32_t maps_top = 395, mutators_top = 247;
    const auto top_of = [](int32_t button) { return button == maps ? maps_top : mutators_top; };
    // Where the ends of the room's own plate stand in its picture.
    constexpr int32_t plate_left = 195, plate_right = 430, plate_top = 461;
    const auto sample = [](const app::Frame& frame, int32_t x, int32_t y) {
        return frame.pixels()[y * frame.stride() + x];
    };
    const auto draw = [&] {
        app::Frame drawn = room;
        OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
        return drawn;
    };
    const auto brightness = [&](const app::Frame& frame, int32_t x, int32_t y) {
        const auto colour = sample(frame, x, y);
        return (colour & 31) + ((colour >> 5) & 31) + ((colour >> 10) & 31);
    };
    // Compares a button's two ends with those of the room's plate.
    const auto ends = [&](const app::Frame& drawn, int32_t button) {
        const int32_t top = top_of(button);
        std::array<int32_t, 2> found{}; // other samples, and how much brighter they are
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < 2 * end; ++x) {
                const int32_t at = button + (x < end ? x : width - 2 * end + x);
                const int32_t from = x < end ? plate_left + x : plate_right + x - end;
                found[0] += sample(drawn, at, top + y) != sample(room, from, plate_top + y);
                found[1] += brightness(drawn, at, top + y) - brightness(room, from, plate_top + y);
            }
        return found;
    };
    constexpr std::array<int32_t, 2> same{};
    namespace words = oa::data::languages;
    words::InterfaceText catalogue;
    {
        std::ifstream file(OA_INTERFACE_WORDS, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        OA_CHECK(!text.empty() && catalogue.add(text));
    }
    for (const std::string_view tag : {"en", "de", "fr", "it", "es"}) {
        const auto* language = words::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            return;
        words::set_interface_language(&catalogue, *language);
        const auto drawn = draw();
        OA_CHECK(ends(drawn, maps) == same && ends(drawn, mutators) == same);
        for (const auto& [button, text] :
             {std::pair{maps, oa::ui::library::words::more_maps},
              std::pair{mutators, oa::ui::library::words::tab_mutators}})
            OA_CHECK(stands_whole(
                runtime,
                drawn,
                {button + end, top_of(button), width - 2 * end, height},
                words::interface_text(text)
            ));
        int32_t frame_changed = 0;
        const auto inside = [&](const oa::ui::kit::Rect& part, int32_t x, int32_t y) {
            return x >= part.x && x < part.x + part.width && y >= part.y &&
                   y < part.y + part.height;
        };
        for (int32_t y = 0; y < room.height(); ++y)
            for (int32_t x = 0; x < room.width(); ++x) {
                const bool button = inside({maps, maps_top, width, height}, x, y) ||
                                    inside({mutators, mutators_top, width, height}, x, y) ||
                                    inside({383, 85, 17, 17}, x, y);
                frame_changed += !button && sample(drawn, x, y) != sample(room, x, y);
            }
        OA_CHECK(frame_changed == 0);
    }
    words::set_interface_language(nullptr, words::english());

    const auto rest = draw();
    app::MenuEvent pointer{};
    const auto point = [&](app::MenuEvent::Kind kind, int32_t x, int32_t y) {
        pointer.kind = kind;
        pointer.x = x;
        pointer.y = y;
        std::ignore = calls::take_menu_input(runtime, pointer);
        return draw();
    };
    using Kind = app::MenuEvent::Kind;
    const auto over = point(Kind::move, maps + width / 2, maps_top + height / 2);
    OA_CHECK(ends(over, maps)[1] > 0 && ends(over, mutators) == same);
    const auto other = point(Kind::move, mutators + width / 2, mutators_top + height / 2);
    OA_CHECK(ends(other, mutators)[1] > 0 && ends(other, maps) == same);
    const auto held = point(Kind::press, mutators + width / 2, mutators_top + height / 2);
    OA_CHECK(ends(held, mutators) == ends(other, mutators));
    OA_CHECK(!std::equal(held.pixels(), held.pixels() + held.pixel_count(), other.pixels()));
    // Letting go away from the button opens nothing and leaves both as they were.
    std::ignore = point(Kind::move, 320, 250);
    const auto left = point(Kind::release, 320, 250);
    OA_CHECK(!world.find("oa.mutators.use"));
    OA_CHECK(std::equal(left.pixels(), left.pixels() + left.pixel_count(), rest.pixels()));
}

/// The same settings go to a player of the original game with either brain.
/// An engine peer gets the choice separately, once per change.
void seat_messages(World& world) {
    using Probe = app::LoadProbe;
    auto& runtime = world.runtime;
    runtime.in_room = true;
    const auto records = [&](bool engine, bool choose) {
        runtime.lan = std::make_unique<app::LanRoom>(true, std::cout, quiet);
        auto& room = *runtime.lan;
        Probe::note_engine_peer(room, engine);
        Probe::arm(room, 100, 200);
        Probe::reach(room, app::LanStage::seated);
        (void)Probe::take_sent(room);
        auto& game = Probe::game(room);
        auto& computer = game.players[2];
        computer.occupied = 1;
        computer.status = 2;
        computer.directplay_id = 300;
        computer.player_info = 3;
        ++game.player_count;
        Probe::info(room, 2) = Probe::info(room, 0);
        if (choose) {
            calls::set_room_brain(runtime, 2, {.brain = "ridge-walker", .level = "second"}, false);
            world.layer->tick();
        }
        Probe::publish_setup(room);
        const auto sent = Probe::take_sent(room);
        world.layer->tick();
        OA_CHECK(Probe::take_sent(room).empty());
        return sent;
    };
    const auto plain = records(false, false);
    OA_CHECK(!plain.empty());
    OA_CHECK(records(false, true) == plain);
    const auto named = records(true, true);
    OA_CHECK(named.size() == plain.size() + 1);
    runtime.lan.reset();
    runtime.in_room = false;
    world.layer->tick();
}

/// A computer player's brain button opens the picker on the installed
/// brains, and USE THIS gives that seat the brain, level and option.
void a_brain_is_chosen(World& world) {
    auto& runtime = world.runtime;
    // The folder is listed again as the room opens.
    runtime.in_setup = false;
    world.layer->tick();
    OA_CHECK(!world.find("oa.mutators"));
    world.open_room();
    OA_CHECK(!world.find("oa.brain-seat.0"));
    OA_CHECK(stands_at(world.find("oa.brain-seat.1"), 383, 85, 17, 17));
    OA_CHECK(!world.find("oa.brain-seat.2"));
    the_room_draws_its_buttons(world);
    the_hint_names_the_brain(world);
    the_plates_stand_in_the_frame(world);

    const auto& battle = *runtime.setup_battle;
    world.click("oa.brain-seat.1");
    OA_CHECK(world.find("oa.brain-menu.row.built-in"));
    if (!world.find("oa.brain-menu.row.built-in"))
        return;
    OA_CHECK(world.find("oa.brain-menu.get-brains"));
    OA_CHECK(!world.find("oa.brain-menu.options"));
    world.press(app::MenuEvent::Kind::key, app::menu_keys::escape);
    OA_CHECK(!world.find("oa.brain-menu.row.built-in"));
    OA_CHECK(battle.brains[1].empty() && battle.brain_choices[1].brain.empty());

    world.click("oa.brain-seat.1");
    world.click("oa.brain-menu.row.ridge-walker");
    OA_CHECK(battle.brains[1] == "ridge-walker");
    OA_CHECK(battle.brain_choices[1].level == "patrol");
    OA_CHECK(seat_hint(runtime) == "Computer player: Ridge Walker (Patrol)");
    world.click("oa.brain-seat.1");
    world.click("oa.brain-menu.level.next");
    OA_CHECK(battle.brain_choices[1].level == "second");
    // The help line follows the level while the menu is open.
    world.layer->tick();
    OA_CHECK(calls::room_brain_help(runtime) == "Computer player: Ridge Walker (Second)");
    world.click("oa.brain-menu.level.previous");
    OA_CHECK(battle.brain_choices[1].level == "patrol");
    world.click("oa.brain-menu.every-seat");
    OA_CHECK(battle.brains[0].empty());
    world.click("oa.brain-menu.options");
    OA_CHECK(world.layer->find(brain_picker) != nullptr);
    // The room's picture is the picker's smallest window, whose details are a page.
    world.click("oa.brains.details");
    world.click("oa.brains.level", 0.75F);
    world.click("oa.brains.option.hold", 0.75F);
    world.click("oa.brains.back");
    world.click("oa.brains.use");
    OA_CHECK(world.layer->find(brain_picker) == nullptr);
    OA_CHECK(battle.brains[1] == "ridge-walker" && battle.brains[0].empty());
    const auto& choice = battle.brain_choices[1];
    OA_CHECK(choice.brain == "ridge-walker" && choice.level == "second");
    OA_CHECK(choice.options.size() == 1);
    OA_CHECK(
        choice.options.size() == 1 && choice.options[0].first == "hold" &&
        choice.options[0].second == "true"
    );
    // The button's picker opens on what the seat has.
    oa::app::SetupShown shown;
    const auto& game = world.layer->game();
    OA_CHECK(game.setup_shown(game.context, shown));
    OA_CHECK(shown.seats.size() == 1 && shown.seats[0].choice.level == "second");
    OA_CHECK(shown.seats.size() == 1 && !shown.seats[0].name.empty());
    OA_CHECK(shown.host);

    // The game's own player has no level in the full picker, on its page or in the footer.
    const auto words = [&](std::string_view name) {
        const auto control = world.find(name);
        return control ? control->text : std::string("no control ") + std::string(name);
    };
    world.click("oa.brain-seat.1");
    world.click("oa.brain-menu.options");
    OA_CHECK(words("oa.brains.summary") == "Ridge Walker · Second");
    world.click("oa.brains.row.built-in");
    OA_CHECK(words("oa.brains.summary") == "Built-in");
    world.click("oa.brains.details");
    OA_CHECK(words("oa.brains.name") == "Built-in computer player");
    OA_CHECK(!world.find("oa.brains.level"));
    const auto* picker = world.layer->find(brain_picker);
    OA_CHECK(picker != nullptr);
    if (picker != nullptr)
        for (const auto& item : picker->display_list().items)
            OA_CHECK(item.text != "Level" && item.text.find("Difficulty") == std::string::npos);
    world.click("oa.brains.back");
    world.click("oa.brains.cancel");
    OA_CHECK(battle.brains[1] == "ridge-walker");
}

/// Each game's own player as a brain is offered in that game alone. Both
/// packages are installed, as a player of both games may have them.
void each_game_offers_its_own_classic(World& world, const fs::path& user) {
    namespace layer = oa::ui::oa_layer;
    const auto folder = user / "Brains";
    for (const char* id : {"classic", "classic-kingdoms"})
        fs::copy(fs::path(OA_BRAINS_FOLDER) / id, folder / id, fs::copy_options::recursive);
    world.open_room();
    world.click("oa.brain-seat.1");
    OA_CHECK(world.find("oa.brain-menu.row.built-in"));
    OA_CHECK(world.find("oa.brain-menu.row.classic-kingdoms"));
    OA_CHECK(!world.find("oa.brain-menu.row.classic"));
    world.click("oa.brain-menu.row.classic-kingdoms");
    const auto& battle = *world.runtime.setup_battle;
    OA_CHECK(battle.brains[1] == "classic-kingdoms");
    OA_CHECK(battle.brain_choices[1].level == "standard");
    // It has one level, which the help line leaves out.
    world.layer->tick();
    OA_CHECK(seat_hint(world.runtime) == "Computer player: Classic Kingdoms");

    // Total Annihilation's picker shows an installed Classic Kingdoms as one
    // that cannot play there, and Classic as one that can.
    const auto installed = oa::data::brain_library::list_installed(folder);
    const auto unfit_in = [&](std::string_view game, std::string_view id) {
        layer::BrainListHold hold;
        layer::BrainListSources sources;
        sources.installed = &installed;
        sources.base_game = game;
        for (const auto& brain : layer::list_picker_brains(hold, sources))
            if (brain.id == id)
                return !brain.unfit.empty();
        OA_CHECK(false);
        return false;
    };
    namespace profiles = oa::data::mod_profile;
    OA_CHECK(unfit_in(profiles::base_game_id, "classic-kingdoms"));
    OA_CHECK(!unfit_in(profiles::base_game_id, "classic"));
    OA_CHECK(!unfit_in(profiles::kingdoms_base_game_id, "classic-kingdoms"));
    for (const char* id : {"classic", "classic-kingdoms"})
        fs::remove_all(folder / id);
}

/// Tab, Shift with Tab and the pad reach the layer's buttons after the room's
/// own controls, and Enter opens the picker of the one it is on.
void keys_reach_the_buttons(World& world) {
    using Kind = app::MenuEvent::Kind;
    auto& runtime = world.runtime;
    const auto focus = [&] {
        return runtime.pad_focus ? runtime.pad_focus->name : std::string("nothing");
    };
    runtime.pad_focus.reset();
    // Before the first control comes the last: the computer player's button.
    world.press(Kind::pad, oa::ui::pad_controls::gamepad_left_shoulder);
    OA_CHECK(focus() == "oa.brain-seat.1");
    world.press(Kind::pad, oa::ui::pad_controls::gamepad_left_shoulder);
    OA_CHECK(focus() == "oa.mutators");
    // The top edge of the ring above Mutators lights up and clears again
    // when Tab moves to the next seat.
    const auto ring_shown = [&] {
        app::Frame drawn(640, 480);
        std::fill_n(drawn.pixels(), drawn.pixel_count(), uint16_t{});
        OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
        constexpr int32_t centre = 494, plate_top = 247;
        return drawn.pixels()[(plate_top - 1) * drawn.stride() + centre] != 0 ||
               drawn.pixels()[(plate_top - 2) * drawn.stride() + centre] != 0;
    };
    // The ring is as far below the plate as above it.
    const auto ring_fits = [&](int32_t centre, int32_t plate_top) {
        constexpr int32_t widest = 3;
        const int32_t plate_bottom = plate_top + 16;
        app::Frame drawn(640, 480);
        std::fill_n(drawn.pixels(), drawn.pixel_count(), uint16_t{});
        OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
        const auto lit = [&](int32_t y) {
            return drawn.pixels()[y * drawn.stride() + centre] != 0;
        };
        int32_t above = 0, below = 0;
        while (above < widest && !lit(plate_top - 1 - above))
            ++above;
        while (below < widest && !lit(plate_bottom + below))
            ++below;
        return above < widest && above == below;
    };
    constexpr int32_t maps_centre = 394, mutators_centre = 494;
    OA_CHECK(ring_shown());
    OA_CHECK(ring_fits(mutators_centre, 247));
    world.press(Kind::pad, oa::ui::pad_controls::gamepad_left_shoulder);
    OA_CHECK(focus() == "oa.more-maps");
    OA_CHECK(ring_fits(maps_centre, 395));
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(focus() == "oa.mutators");
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(!ring_shown());
    OA_CHECK(focus() == "oa.brain-seat.1");
    OA_CHECK(runtime.pad_focus && runtime.pad_focus->x == 383 && runtime.pad_focus->y == 85);

    runtime.pending.clear();
    world.press(Kind::key, app::menu_keys::enter);
    OA_CHECK(!runtime.showing_battle && !runtime.battle && runtime.skirmish);
    OA_CHECK(world.find("oa.brain-menu.row.ridge-walker"));
    world.click("oa.brain-menu.options");
    OA_CHECK(world.layer->find(brain_picker) != nullptr);
    world.click("oa.brains.cancel");
    OA_CHECK(world.layer->find(brain_picker) == nullptr);
    OA_CHECK(focus() == "oa.brain-seat.1");

    world.press(Kind::key, ' ');
    OA_CHECK(world.find("oa.brain-menu.level.next"));
    world.press(Kind::key, app::menu_keys::escape);

    // A press on the room's own controls leaves Enter to the room.
    app::MenuEvent pointer{};
    pointer.kind = Kind::press;
    pointer.x = 320;
    pointer.y = 470;
    std::ignore = calls::take_menu_input(runtime, pointer);
    pointer.kind = Kind::release;
    std::ignore = calls::take_menu_input(runtime, pointer);
    OA_CHECK(focus() == "nothing");
    world.press(Kind::pad, oa::ui::pad_controls::gamepad_left_shoulder);
    OA_CHECK(focus() == "oa.brain-seat.1");

    // The room's file lists Play first.
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(focus() == "Play");
    runtime.keyboard.update(app::menu_keys::left_shift, true);
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(focus() == "oa.brain-seat.1");
    runtime.keyboard.update(app::menu_keys::left_shift, false);

    // A room that is gone takes its buttons with it.
    runtime.in_setup = false;
    world.layer->tick();
    OA_CHECK(runtime.setup_stops.empty());
    runtime.in_setup = true;
    world.layer->tick();
    OA_CHECK(runtime.setup_stops.size() == 3);
    OA_CHECK(world.find("oa.more-maps"));
}

/// Play starts a match with what the two pickers left in the room: its
/// report names the mutator's changed range and the seat's brain, level and
/// option.
void the_match_plays_the_choices(World& world) {
    auto& runtime = world.runtime;
    world.click("oa.mutators");
    world.click("oa.mutators.row.far-shot.switch");
    world.click("oa.mutators.use");
    runtime.headless = true;
    runtime.frame.emplace(640, 480);
    runtime.pending.clear();
    const auto& controls = runtime.skirmish->panel().children;
    const auto play =
        std::ranges::find_if(controls, [](const auto& w) { return w.name.text == "Play"; });
    OA_CHECK(play != controls.end());
    if (play == controls.end())
        return;
    const auto at = static_cast<std::size_t>(play - controls.begin());
    OA_CHECK(runtime.skirmish->click(at, play->x + 4, play->y + 4) == setup::Outcome::play);
    OA_CHECK(calls::start_skirmish(runtime));
    std::string report;
    for (const auto& line : runtime.pending)
        report += line + '\n';
    bool whole = true;
    for (const std::string_view words :
         {"Ready for play.",
          "Mutators: ARAKING weapon 1 range 40,",
          "\"far-shot\"",
          "brain match: seat 2 ",
          "ridge-walker",
          "level second",
          "brain match: seat 2 option hold true"})
        if (report.find(words) == std::string::npos) {
            std::fprintf(stderr, "no '%.*s'\n", static_cast<int>(words.size()), words.data());
            whole = false;
        }
    OA_CHECK(whole);
    if (!whole)
        std::fprintf(stderr, "%s\n", report.c_str());

    // The layer is not asked about a room during a match, so it still lists
    // the room's buttons. The battle's menus keep Tab and their clicks.
    world.layer->tick();
    OA_CHECK(!runtime.setup_stops.empty());
    OA_CHECK(calls::setup_buttons(runtime).empty());
    app::MenuEvent tab{};
    tab.kind = app::MenuEvent::Kind::key;
    tab.key = app::menu_keys::tab;
    OA_CHECK(!calls::take_setup_button_key(runtime, tab));
}

/// Where the buttons stand: a dialog hides them, a guest only looks, and a room the War Room
/// launched has none.
void rooms_without_a_choice(World& world) {
    auto& runtime = world.runtime;
    const auto& game = world.layer->game();
    const auto shown = [&](oa::app::SetupShown& setup) {
        setup = {};
        return game.setup_shown(game.context, setup);
    };
    oa::app::SetupShown setup;
    OA_CHECK(shown(setup) && setup.seats.size() == 1);
    runtime.behind_dialog.emplace(1, 1);
    OA_CHECK(!shown(setup));
    runtime.behind_dialog.reset();
    runtime.showing_battle = true;
    OA_CHECK(!shown(setup));
    runtime.showing_battle = false;

    runtime.skirmish.reset();
    OA_CHECK(!shown(setup));
    runtime.in_setup = false;

    runtime.lan = std::make_unique<app::LanRoom>(false, std::cout, quiet);
    runtime.in_room = true;
    OA_CHECK(shown(setup) && setup.seats.empty() && !setup.host);
    OA_CHECK(setup.kind == oa::ui::mutator_picker::Setup::multiplayer);
    // A guest cannot change what the host chose.
    game.set_mutators(game.context, {{.id = "far-shot"}});
    OA_CHECK(runtime.mutators.empty());
    runtime.war_room_launch_active = true;
    OA_CHECK(!shown(setup));
    runtime.war_room_launch_active = false;
    runtime.in_room = false;
    OA_CHECK(!shown(setup));
    runtime.lan.reset();
}

/// Writes one Kingdoms pack, Glen, under the player's Maps folder.
void write_glen(const fs::path& user, bool needs_iron_plague) {
    const auto pack = user / "Maps" / "glens";
    const std::string needs =
        needs_iron_plague ? "requiredExpansions: [\"iron-plague\"]\n" : std::string{};
    write(
        pack / "oamap.yaml",
        "oamap: 1\nid: \"glens\"\nname: \"Glens\"\nversion: \"1.0\"\n"
        "author: {name: \"Ada\"}\n"
        "packaging: {revision: 1, date: \"2026-11-01\", packager: \"Ada\"}\n"
        "supportedGames: [\"kingdoms\"]\n" +
            needs +
            "maps:\n  - stem: \"00Glen\"\n    name: \"Glen\"\n    size: \"5x5\"\n"
            "    players: 2\n    files: [maps/00Glen.ota, maps/00Glen.tnt]\n"
    );
    write(pack / "maps" / "00Glen.ota", " ");
    write(pack / "maps" / "00Glen.tnt", " ");
}

void type_query(World& world, std::string_view query) {
    world.click("oa.maps-search");
    app::MenuEvent event{};
    event.kind = app::MenuEvent::Kind::text;
    event.text = std::string(query);
    std::ignore = calls::take_menu_input(world.runtime, event);
    world.layer->tick();
}

bool list_says(const OaLayer& layer, std::string_view words) {
    const auto* top = layer.top();
    if (top == nullptr)
        return false;
    for (const auto& item : top->display_list().items) {
        if (item.text.find(words) != std::string::npos)
            return true;
        for (const auto& line : item.lines)
            if (line.find(words) != std::string::npos)
                return true;
    }
    return false;
}

/// More maps opens the picture browser. A pack map comes back as stem@pack-id,
/// and closing without a choice leaves the map. Y on the map list opens it too,
/// and so does More maps in a network room.
void more_maps_opens_the_picture_browser(const fs::path& installation) {
    const auto user = oa::test::make_scratch_directory("kingdoms-map-browser");
    write_glen(user, false);
    World world(installation, user);
    world.open_room();
    const auto before = world.runtime.setup_battle->map;
    world.click("oa.more-maps");
    OA_CHECK(world.layer->find("map-browser") != nullptr);
    OA_CHECK(world.layer->find("library") == nullptr);
    type_query(world, "00Glen@glens");
    world.click("oa.maps-card-00glen-glens");
    world.click("oa.maps-select");
    OA_CHECK(world.runtime.setup_battle->map == "00Glen@glens");
    OA_CHECK(before != world.runtime.setup_battle->map);
    OA_CHECK(
        app::pack_map_problem(calls::packages_folder(world.runtime), "00Glen@glens", false).empty()
    );
    world.click("oa.more-maps");
    world.click("oa.maps-cancel");
    OA_CHECK(world.layer->find("map-browser") == nullptr);
    OA_CHECK(world.runtime.setup_battle->map == "00Glen@glens");

    OA_CHECK(world.runtime.skirmish->open(setup::Page::choose_map, "00Glen@glens"));
    world.press(app::MenuEvent::Kind::pad, oa::ui::pad_controls::gamepad_north);
    OA_CHECK(world.layer->find("map-browser") != nullptr);
    world.click("oa.maps-cancel");

    world.runtime.skirmish.reset();
    world.runtime.in_setup = false;
    world.runtime.lan = std::make_unique<app::LanRoom>(false, std::cout, quiet);
    world.runtime.in_room = true;
    world.layer->tick();
    world.click("oa.more-maps");
    OA_CHECK(world.layer->find("map-browser") != nullptr);
}

/// A pack that needs Iron Plague stays grey, with the Library's own sentence,
/// and Select does not change the room.
void a_map_that_needs_iron_plague_stays_grey(const fs::path& installation) {
    const auto user = oa::test::make_scratch_directory("kingdoms-map-browser-iron");
    write_glen(user, true);
    World world(installation, user);
    // The installed game includes Iron Plague. This is the switch that turns it off.
    world.runtime.options.set_flag("", "PretendNoExpansion", true);
    // Wide enough that the footer's reason is the whole sentence.
    world.runtime.screen.width = 1280;
    world.runtime.screen.height = 800;
    world.open_room();
    const auto kept = world.runtime.setup_battle->map;
    world.click("oa.more-maps");
    type_query(world, "00Glen@glens");
    world.click("oa.maps-card-00glen-glens");
    OA_CHECK(
        list_says(*world.layer, "Needs Iron Plague, which is off. Turn it on in the Library.")
    );
    const auto select = world.find("oa.maps-select");
    OA_CHECK(select.has_value() && !select->enabled);
    OA_CHECK(world.runtime.setup_battle->map == kept);

    // German is one of the shipped languages. The two listed sentences join
    // into the line the card shows.
    world.click("oa.maps-cancel");
    namespace words = oa::data::languages;
    words::InterfaceText catalogue;
    {
        std::ifstream file(OA_INTERFACE_WORDS, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        OA_CHECK(!text.empty() && catalogue.add(text));
    }
    const auto* german = words::find_by_tag("de");
    OA_CHECK(german != nullptr);
    if (german != nullptr)
        words::set_interface_language(&catalogue, *german);
    world.runtime.screen.width = 1920;
    world.runtime.screen.height = 1080;
    world.click("oa.more-maps");
    type_query(world, "00Glen@glens");
    world.click("oa.maps-card-00glen-glens");
    // The footer keeps both sentences and ends a line that will not fit.
    OA_CHECK(list_says(*world.layer, "Braucht Iron Plague, und das ist aus."));
    OA_CHECK(list_says(*world.layer, "Schalte es in der Biblioth"));
    words::set_interface_language(nullptr, words::english());
}

/// One card the grid is showing, with the line under its title read apart.
struct ShownCard {
    std::string title{};
    int32_t players{};
    int32_t across{};
    int32_t down{};
    int colours{};
};

/// How many different colours a card's picture uses. Two is enough to tell a
/// map from an empty preview.
int picture_colours(const oa::ui::kit::artless::RgbaPicture& picture) {
    if (!oa::ui::kit::artless::picture_drawable(picture))
        return 0;
    uint32_t first = 0;
    bool have = false;
    const auto pixels = picture.pixels;
    for (std::size_t at = 0; at + 3 < pixels.size(); at += 4) {
        const uint32_t colour = static_cast<uint32_t>(pixels[at]) |
                                static_cast<uint32_t>(pixels[at + 1]) << 8 |
                                static_cast<uint32_t>(pixels[at + 2]) << 16;
        if (!have) {
            first = colour;
            have = true;
        } else if (colour != first) {
            return 2;
        }
    }
    return have ? 1 : 0;
}

/// The next whole number in a card's line, or nothing when the line ends.
std::optional<int32_t> next_number(std::string_view text, std::size_t& at) {
    while (at < text.size() && (text[at] < '0' || text[at] > '9'))
        ++at;
    if (at >= text.size())
        return std::nullopt;
    int32_t value = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        value = value * 10 + (text[at] - '0');
        ++at;
    }
    return value;
}

/// A card in view: its players and its two sides, from the line under the title.
std::optional<ShownCard> shown_card(const oa::ui::kit::Item& item) {
    if (item.role != oa::ui::kit::Role::card)
        return std::nullopt;
    const auto* look = std::get_if<oa::ui::kit::CardLook>(&item.look);
    if (look == nullptr)
        return std::nullopt;
    std::size_t at = 0;
    const auto players = next_number(look->subtitle, at);
    const auto across = next_number(look->subtitle, at);
    const auto down = next_number(look->subtitle, at);
    if (!players || !across || !down)
        return std::nullopt;
    ShownCard card;
    card.title = look->title;
    card.players = *players;
    card.across = *across;
    card.down = *down;
    card.colours = picture_colours(look->picture);
    return card;
}

std::vector<ShownCard> cards_in_view(const OaLayer& layer) {
    std::vector<ShownCard> cards;
    const auto* top = layer.top();
    if (top == nullptr)
        return cards;
    for (const auto& item : top->display_list().items)
        if (auto card = shown_card(item))
            cards.push_back(std::move(*card));
    return cards;
}

char size_letter(const ShownCard& card) {
    const int32_t longer = std::max(card.across, card.down);
    namespace mb = oa::ui::map_browser;
    if (longer <= mb::small_side_most)
        return 'S';
    if (longer <= mb::medium_side_most)
        return 'M';
    return 'L';
}

void show_frames(World& world, int count) {
    for (int frame = 0; frame < count; ++frame)
        world.layer->tick();
}

/// A map of the game has a picture of more than one colour, a size and a
/// player count. Small keeps the small maps and drops a wider one.
void a_game_map_shows_its_picture_its_size_and_its_players(const fs::path& installation) {
    const auto user = oa::test::make_scratch_directory("kingdoms-map-browser-picture");
    World world(installation, user);
    world.runtime.screen.width = 1280;
    world.runtime.screen.height = 800;
    world.open_room();
    world.click("oa.more-maps");
    // A few maps a frame: the first screen's pictures are in by now.
    show_frames(world, 40);
    bool pictured = false;
    for (const auto& card : cards_in_view(*world.layer))
        if (card.colours > 1 && card.players > 0)
            pictured = true;
    OA_CHECK(pictured);

    world.click("oa.maps-size.s");
    const auto small = cards_in_view(*world.layer);
    OA_CHECK(!small.empty());
    std::string kept;
    for (const auto& card : small) {
        OA_CHECK(size_letter(card) == 'S');
        kept = card.title;
    }
    world.click("oa.maps-size.m");
    const auto medium = cards_in_view(*world.layer);
    OA_CHECK(!medium.empty());
    bool dropped = !kept.empty();
    for (const auto& card : medium) {
        OA_CHECK(size_letter(card) == 'M');
        if (card.title == kept)
            dropped = false;
    }
    OA_CHECK(dropped);
}

#if defined(__linux__)
/// A battle the War Room launches is hosted with the launch's mutators, not
/// with the set a player chose in another room.
void a_launched_battle_keeps_the_launch(World& world) {
    auto& runtime = world.runtime;
    const auto& game = world.layer->game();
    world.open_room();
    game.set_mutators(game.context, {{.id = "far-shot"}});
    OA_CHECK(runtime.mutators.size() == 1);
    runtime.skirmish.reset();
    runtime.in_setup = false;
    // The room binds an address no other test has.
    const auto address = app::tests::loopback_address(115);
    ::setenv("OA_KINGDOMS_BIND_ADDRESS", address.c_str(), 1);
    runtime.war_room.take_launch = [](void*, app::WarRoomLaunch* launch) {
        launch->hosting = true;
        launch->player_name = "Ada";
        launch->session = "Night";
        return true;
    };
    runtime.in_war_room = true;
    std::ignore = calls::drive_war_room_launch(runtime);
    OA_CHECK(runtime.war_room_launch_active && runtime.lan);
    OA_CHECK(runtime.lan && runtime.lan->match_mutators().empty());
    runtime.lan.reset();
    ::unsetenv("OA_KINGDOMS_BIND_ADDRESS");
}
#endif

} // namespace

int main() {
    const auto installation =
        oa::test::require_kingdoms_game_directory("the pickers of the skirmish room");
    const auto user = oa::test::make_scratch_directory("kingdoms-setup-pickers");
    more_maps_opens_the_picture_browser(installation);
    a_map_that_needs_iron_plague_stays_grey(installation);
    a_game_map_shows_its_picture_its_size_and_its_players(installation);
    app::tests::install_far_shot(user / "Mutators");
    {
        World world(installation, user);
        mutators_are_chosen(world);
        install_brain(user);
        a_brain_is_chosen(world);
        rooms_without_a_choice(world);
        seat_messages(world);
#if defined(__linux__)
        // Only Linux routes a loopback address of the test's own.
        a_launched_battle_keeps_the_launch(world);
#else
        app::tests::leave_out_rooms("a battle the War Room launches");
#endif
    }
    {
        World world(installation, user);
        each_game_offers_its_own_classic(world, user);
    }
    {
        // A second run finds the brain installed and starts the match.
        World world(installation, user);
        world.open_room();
        a_brain_is_chosen(world);
        keys_reach_the_buttons(world);
        the_match_plays_the_choices(world);
    }
    {
        World world(installation, user);
        auto& runtime = world.runtime;
        runtime.preferences_file = user / "preferences.conf";
        oa::platform::preferences::save(
            *runtime.preferences_file, {{"open-annihilation.brain.default", "ridge-walker"}}
        );
        world.open_room();
        const auto& battle = *runtime.setup_battle;
        OA_CHECK(battle.brains[0].empty());
        OA_CHECK(battle.brains[1] == "ridge-walker");
        OA_CHECK(battle.brain_choices[1].brain == "ridge-walker");
        // A player who chose the built-in opponent keeps that choice on the next frame.
        calls::set_room_brain(runtime, 1, {}, false);
        world.layer->tick();
        OA_CHECK(battle.brains[1] == "builtin");
        world.click("oa.brain-seat.1");
        world.click("oa.brain-menu.get-brains");
        OA_CHECK(!runtime.in_setup);
        OA_CHECK(world.find("oa.library.tab.brains"));
    }
    fs::remove_all(user);
    SDL_Quit();
    return oa::test::check_exit_status();
}
