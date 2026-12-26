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

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/data/mods/archive_mount.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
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
    app::Runtime runtime{};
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
    OA_CHECK(stands_at(world.find("oa.mutators"), 444, 2, 140, 18));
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

/// The game draws a computer player's brain button in the room's look, as it draws Mutators,
/// and its word fits in the engine's own translations. The layer draws neither button.
void the_room_draws_its_buttons(World& world) {
    auto& runtime = world.runtime;
    const auto* buttons = world.layer->find("setup-buttons");
    OA_CHECK(buttons != nullptr && buttons->display_list().items.empty());
    constexpr int32_t left = 2, top = 83, width = 60, height = 21, row = 22;
    constexpr uint16_t white = 0x7fff;
    namespace words = oa::data::languages;
    words::InterfaceText catalogue;
    {
        std::ifstream file(OA_INTERFACE_WORDS, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        OA_CHECK(!text.empty() && catalogue.add(text));
    }
    std::vector<std::vector<uint16_t>> pictures;
    for (const std::string_view tag : {"en", "de", "fr", "it", "es"}) {
        const auto* language = words::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            return;
        words::set_interface_language(&catalogue, *language);
        app::Frame drawn(640, 480);
        std::fill_n(drawn.pixels(), drawn.pixel_count(), white);
        OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
        const auto sample = [&](int32_t x, int32_t y) {
            return static_cast<uint16_t>(drawn.pixels()[y * drawn.stride() + x] & white);
        };
        // A dark ground with lighter letters, which keep clear of its edges. The next row is
        // empty and has none.
        const auto ground = sample(left, top);
        OA_CHECK(ground != white);
        int32_t letters = 0;
        std::vector<uint16_t> picture;
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x) {
                const bool letter = sample(left + x, top + y) != ground;
                letters += letter;
                picture.push_back(sample(left + x, top + y));
                OA_CHECK(!letter || (x > 0 && x < width - 1));
                OA_CHECK(sample(left + x, top + row + y) == white);
            }
        OA_CHECK(letters > 60);
        OA_CHECK(sample(left + width, top) == white);
        pictures.push_back(std::move(picture));
    }
    OA_CHECK(pictures[0] != pictures[1]);
    words::set_interface_language(nullptr, words::english());
}

/// Tells whether words stand whole in a part of a picture: every sample of theirs, drawn
/// alone with room on all sides, is there at one place.
bool stands_whole(
    app::Runtime& runtime,
    const app::Frame& drawn,
    const oa::ui::kit::Rect& part,
    std::string_view text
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
                    return x >= part.x && x < part.x + part.width && y >= part.y &&
                           y < part.y + part.height &&
                           drawn.pixels()[y * drawn.stride() + x] == letter.sample;
                }))
                return true;
    return false;
}

/// More maps and Mutators stand in the room's own frame. The carved ends of the plate
/// under the room's help line close each of them, in every language, with no word cut, and
/// the frame around them and along its lower edge stays. The one the pointer is on is
/// brighter, and its words move while it is held.
void the_plates_stand_in_the_frame(World& world) {
    auto& runtime = world.runtime;
    app::Frame room(640, 480);
    OA_CHECK(
        app::draw_panel(*runtime.store, runtime.skirmish->panel(), room, runtime.pictures).empty()
    );
    constexpr int32_t maps = 56, mutators = 444, top = 2, width = 140, height = 16, end = 15;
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
                {button + end, top, width - 2 * end, height},
                words::interface_text(text)
            ));
        int32_t frame_changed = 0;
        for (int32_t y = 0; y < top + height + 4; ++y)
            for (int32_t x = 0; x < room.width(); ++x) {
                const bool inside =
                    y >= top && y < top + height &&
                    ((x >= maps && x < maps + width) || (x >= mutators && x < mutators + width));
                frame_changed += !inside && sample(drawn, x, y) != sample(room, x, y);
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
    const auto over = point(Kind::move, maps + width / 2, top + height / 2);
    OA_CHECK(ends(over, maps)[1] > 0 && ends(over, mutators) == same);
    const auto other = point(Kind::move, mutators + width / 2, top + height / 2);
    OA_CHECK(ends(other, mutators)[1] > 0 && ends(other, maps) == same);
    const auto held = point(Kind::press, mutators + width / 2, top + height / 2);
    OA_CHECK(ends(held, mutators) == ends(other, mutators));
    OA_CHECK(!std::equal(held.pixels(), held.pixels() + held.pixel_count(), other.pixels()));
    // Letting go away from the button opens nothing and leaves both as they were.
    std::ignore = point(Kind::move, 320, 250);
    const auto left = point(Kind::release, 320, 250);
    OA_CHECK(!world.find("oa.mutators.use"));
    OA_CHECK(std::equal(left.pixels(), left.pixels() + left.pixel_count(), rest.pixels()));
}

/// The installed font supplies the letters of each line, including the three
/// stops after a long name. Changing level leaves the first line alone.
void check_seat(World& world, std::string_view level) {
    auto& runtime = world.runtime;
    app::Frame actual(640, 480), expected(640, 480);
    constexpr int32_t left = 2, top = 83, width = 60, height = 21;
    constexpr uint16_t white = 0x7fff;
    std::fill_n(actual.pixels(), actual.pixel_count(), white);
    OA_CHECK(calls::draw_room_buttons(runtime, actual).empty());
    const auto ground = actual.pixels()[top * actual.stride() + left];
    std::fill_n(expected.pixels(), expected.pixel_count(), ground);
    const std::string font = "times new roman (100).gaf";
    const std::string cut = "Ridge...";
    oa::formats::gui::Widget words;
    for (const auto& line : {cut, std::string(level)}) {
        auto& label = words.children.emplace_back();
        label.kind = oa::formats::gui::Kind::static_widget;
        label.x = left + 3;
        label.y = top + (words.children.size() == 1 ? 0 : 10);
        label.width = 54;
        label.height = 10;
        label.state_count = 1;
        label.font.name.text = font;
        oa::kingdoms::ui::gui::panel::caption(label, line, 5);
    }
    OA_CHECK(app::draw_controls(*runtime.store, words, expected, runtime.pictures).problem.empty());
    for (int y = top; y < top + height; ++y) {
        const auto* want = expected.pixels() + expected.stride() * y + left;
        const auto* got = actual.pixels() + actual.stride() * y + left;
        OA_CHECK(std::equal(want, want + width, got));
    }
}

/// The same settings go to a player of the original game with either brain.
/// An engine peer gets the choice separately, once per change.
void seat_messages(World& world) {
    using Probe = app::LoadProbe;
    auto& runtime = world.runtime;
    runtime.in_room = true;
    const auto records = [&](bool engine, bool choose) {
        runtime.lan = std::make_unique<app::LanRoom>(true, std::cout);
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
    OA_CHECK(stands_at(world.find("oa.brain-seat.1"), 2, 83, 60, 21));
    OA_CHECK(!world.find("oa.brain-seat.2"));
    the_room_draws_its_buttons(world);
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
    check_seat(world, "Patrol");
    world.click("oa.brain-seat.1");
    world.click("oa.brain-menu.level.next");
    OA_CHECK(battle.brain_choices[1].level == "second");
    check_seat(world, "Second");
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
        constexpr int32_t centre = 514;
        return drawn.pixels()[centre] != 0 || drawn.pixels()[drawn.stride() + centre] != 0;
    };
    // The ring is as far below the plate as above it.
    const auto ring_fits = [&](int32_t centre) {
        constexpr int32_t plate_top = 2, plate_bottom = 18;
        app::Frame drawn(640, 480);
        std::fill_n(drawn.pixels(), drawn.pixel_count(), uint16_t{});
        OA_CHECK(calls::draw_room_buttons(runtime, drawn).empty());
        const auto lit = [&](int32_t y) {
            return drawn.pixels()[y * drawn.stride() + centre] != 0;
        };
        int32_t above = 0, below = 0;
        while (above < plate_top && !lit(plate_top - 1 - above))
            ++above;
        while (below < plate_top && !lit(plate_bottom + below))
            ++below;
        return above < plate_top && above == below;
    };
    constexpr int32_t maps_centre = 126, mutators_centre = 514;
    OA_CHECK(ring_shown());
    OA_CHECK(ring_fits(mutators_centre));
    world.press(Kind::pad, oa::ui::pad_controls::gamepad_left_shoulder);
    OA_CHECK(focus() == "oa.more-maps");
    OA_CHECK(ring_fits(maps_centre));
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(focus() == "oa.mutators");
    world.press(Kind::key, app::menu_keys::tab);
    OA_CHECK(!ring_shown());
    OA_CHECK(focus() == "oa.brain-seat.1");
    OA_CHECK(runtime.pad_focus && runtime.pad_focus->x == 2 && runtime.pad_focus->y == 83);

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

    runtime.lan = std::make_unique<app::LanRoom>(false, std::cout);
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
    runtime.online_table.take_war_room_launch = [](void*, app::WarRoomLaunch* launch) {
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
#endif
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
