// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game mounts its archives, reaches the main menu, draws its
// background picture and says what this start cannot do, from the folder it
// is given and from the variable that names the installation. The device checks use SDL's
// dummy drivers. A stand-in folder's menu names no picture, and the start
// says so.

#include "oa/kingdoms/app/start.hpp"

#include "loading.hpp"
#include "runtime.hpp"
#include "stand_in_menu.hpp"

#include "oa/test/check.hpp"
#include "oa/test/kingdoms_frame.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#ifdef OA_KINGDOMS_TEST_WINDOW
#include <SDL3/SDL.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// The reference installation mounts 16 archives.
constexpr const char* kName = "Total Annihilation: Kingdoms\n";
constexpr const char* kInstalledArchives = "Archives mounted: 16\n";
constexpr const char* kMenu =
    "main menu\n"
    "MainMenu\n"
    "Version\n"
    "PlayComputer\n"
    "PlayStory\n"
    "Options\n"
    "PlayPlayer\n"
    "HelpText\n"
    "Exit\n"
    "Credits\n"
    "Background: anims/TitleScreen.jpg, 640x480\n"
    "Control Version: static at 174,408, 295x14, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, text \"v4.0BB\": its text is drawn.\n"
    "Control PlayComputer: button at 40,192, 149x188, state 2 of 3, picture singlemachine.gaf "
    "SingleMachine0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control PlayStory: button at 242,202, 148x192, state 2 of 3, picture bodgirl.gaf BODGirl0 "
    "frame 2: the main menu makes it a movie button, which draws nothing at rest.\n"
    "Control Options: button at 524,406, 58x56, state 2 of 3, picture MainScreen.gaf "
    "OptionsButton frame 2: its picture is drawn.\n"
    "Control PlayPlayer: button at 419,136, 161x243, state 2 of 3, picture multiknight.gaf "
    "MultiKnight0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control HelpText: static at 172,441, 296x31, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, no text: nothing is drawn.\n"
    "Control Exit: button at 68,407, 39x51, state 2 of 3, picture MainScreen.gaf ExitButton "
    "frame 2: its picture is drawn.\n"
    "Control Credits: button at 67,20, 143x156, state 2 of 3, no picture: the main menu makes "
    "it a movie button, which draws nothing at rest.\n"
    "OA button oa.library Library / Games 542,60 44x44\n"
    "OA button oa.settings Open Annihilation settings 590,60 44x44\n"
    "The intro is not played.\n"
    "The main menu shows its background picture, its controls and the pointer. Options and "
    "Exit show themselves pressed while held, the help line names the control under the "
    "pointer, and Exit ends the game. Play the Machine opens skirmish setup. Credits plays over "
    "the menu.\n"
    "The frame is not presented: this run has no window.\n"
    "The main menu is ready.\n";

std::string
run_installed(const oa::kingdoms::app::Launch& launch, int expected_status, std::string& err) {
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_err);
    OA_CHECK(status == expected_status);
    err = errors.str();
    return output.str();
}

std::string run_from_environment() {
    std::ostringstream output;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    oa::app::GameStartFacts facts;
    facts.headless = true;
    const std::string options[] = {"--skip-intro", "--mute"};
    facts.command_words = options;
    const int status = oa::kingdoms::app::start_from_command_line(facts);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    return output.str();
}

/// Sends the installed selection shortcuts before leaving each match.
void selection_keys(std::ostream& events, bool retry) {
    bool first = true;
    const auto key = [&](int code, int scan, bool down) {
        if (!first)
            events << ',';
        first = false;
        events << R"({"kind":")" << (down ? "key_down" : "key_up") << R"(","scancode":)" << scan
               << R"(,"keycode":)" << code << '}';
    };
    const auto tap = [&](int code, int scan) {
        key(code, scan, true);
        key(code, scan, false);
    };
    if (retry) {
        tap('0', 39);
        return;
    }
    const auto control = [&](bool down) { key(0x400000e0, 224, down); };
    const auto shift = [&](bool down) { key(0x400000e1, 225, down); };
    const auto alt = [&](bool down) { key(0x400000e6, 230, down); };

    // Store all in squad ten. Adding empty squad one keeps the king, replacing clears him.
    control(true);
    tap('a', 4);
    control(false);
    alt(true);
    tap('0', 39);
    alt(false);
    control(true);
    shift(true);
    tap('1', 30);
    shift(false);
    control(false);
    tap('1', 30);
    tap('0', 39);

    // No factories yet. Add the monarch, then replace and extend by what is on screen.
    control(true);
    tap('f', 9);
    shift(true);
    tap('m', 16);
    shift(false);
    tap('f', 9);
    tap('u', 24);
    tap('f', 9);
    shift(true);
    tap('u', 24);
    shift(false);
    control(false);
}

/// Placing without ticking preserves an existing trace and permits another start.
void check_skirmish_start(
    const std::filesystem::path& installation, const std::filesystem::path& scratch
) {
    oa::kingdoms::app::Launch request{.folder = installation, .headless = true};
    request.terrain_map = "Abnar's Terrace";
    request.match_ticks = 0;
    request.seed = 0;
    request.trace_digest = scratch / "previous.oat";
    {
        std::ofstream previous(request.trace_digest, std::ios::binary);
        previous << "previous trace";
    }
    std::string err;
    const auto direct = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        direct.find("Requested match seed: 0\nNo tick trace written.\nTicks run: 0 of 0.") !=
        std::string::npos
    );
    std::ifstream previous(request.trace_digest, std::ios::binary);
    std::string contents;
    std::getline(previous, contents, '\0');
    OA_CHECK(contents == "previous trace");
    const auto map = direct.find("Terrain: Abnar's Terrace, 288x224 cells");
    const auto seed = direct.find("Requested match seed:");
    OA_CHECK(map < seed && seed != std::string::npos);
    if (map >= seed || seed == std::string::npos)
        return;
    const auto start = direct.substr(map, seed - map);
    OA_CHECK(start.find("Unit pool: 1501 slots, 150 per seat, one spare\n") != std::string::npos);
    OA_CHECK(
        start.find("Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells") != std::string::npos
    );
    OA_CHECK(
        start.find("Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells") !=
        std::string::npos
    );
    OA_CHECK(
        start.find(
            "Start 1 ground height: 62\nStart 2 ground height: 62\n"
            "Match types: 70, ARAKING #14, TARNECRO #59\n"
            "Play area: 1152x912 pixels.\n"
            "Loading: Player / TAROS, acknowledgements 1,1, gate 1\n"
            "Terrain loaded: 208 sections, 64512 plots, 16128 sight words.\n"
            "Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey "
            "entries.\n"
            "Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 "
            "splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.\n"
            "Match phase: 3\n"
            "LIVE slot 141 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
            "LIVE slot 177 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    // The two-seat shuffle can also exchange the starts before either slot is drawn.
    request.seed = 2;
    const auto swapped = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        swapped.find(
            "LIVE slot 84 ARAKING #14 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
            "LIVE slot 176 TARNECRO #59 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    // A fixed room skips the draw even without a battle picture.
    request.seed = 7;
    request.input_events = scratch / "fixed.json";
    {
        std::ofstream events(request.input_events);
        events << R"({"steps":[],"random_start_locations":false})";
    }
    const auto fixed = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        fixed.find(
            "LIVE slot 54 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
            "LIVE slot 277 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    request.terrain_map.clear();
    run_installed(request, 2, err);
    OA_CHECK(err == "Skirmish settings need --terrain and --match-ticks.\n");

    oa::kingdoms::app::Launch menu{.folder = installation, .headless = true};
    menu.skip_intro = true;
    menu.mute = true;
    menu.frame_limit = 9;
    menu.input_events = scratch / "play.json";
    {
        std::ofstream events(menu.input_events);
        events << R"({"steps":[)";
        // Start, return to setup and start again before leaving the dialog.
        for (int frame = 2; frame <= 9; ++frame) {
            const int x = frame == 2 ? 121 : frame == 9 ? 78 : 563;
            const int y = frame == 2 ? 298 : 432;
            if (frame != 2)
                events << ',';
            events << R"({"frame":)" << frame << R"(,"events":[)";
            if (frame == 4 || frame == 7) {
                selection_keys(events, frame == 7);
                events << "]}";
                continue;
            }
            if (frame == 5 || frame == 8) {
                events << R"({"kind":"key_down","scancode":41,"keycode":27},)"
                          R"({"kind":"key_up","scancode":41,"keycode":27}]})";
                continue;
            }
            for (const auto* kind : {"pointer_move", "button_down", "button_up"}) {
                if (std::string_view(kind) != "pointer_move")
                    events << ',';
                events << R"({"kind":")" << kind << R"(","x":)" << x << R"(,"y":)" << y << '}';
            }
            events << "]}";
        }
        events << "]}";
    }
    const auto report = run_installed(menu, 0, err);
    OA_CHECK(err.empty());
    // Play uses the session seed. The occupied slot and heading can vary.
    auto menu_start = start.substr(0, start.find("LIVE slot"));
    constexpr std::string_view direct_area = "Play area: 1152x912 pixels.";
    const auto area = menu_start.find(direct_area);
    OA_CHECK(area != std::string::npos);
    if (area == std::string::npos)
        return;
    menu_start.replace(area, direct_area.size(), "Play area: 512x432 pixels.");
    const auto first = report.find(menu_start);
    OA_CHECK(first != std::string::npos);
    if (first == std::string::npos)
        return;
    const auto retry = report.find(menu_start, first + menu_start.size());
    OA_CHECK(retry != std::string::npos);
    const auto check_commanders = [](std::string_view log, bool again) {
        const auto first = log.find("LIVE slot ");
        OA_CHECK(first != std::string_view::npos);
        if (first == std::string_view::npos)
            return;
        const auto second = log.find("LIVE slot ", first + 1);
        OA_CHECK(second != std::string_view::npos);
        if (second == std::string_view::npos)
            return;
        OA_CHECK(log.find(" ARAKING #14 XYZ ", first) < second);
        OA_CHECK(log.find(" TARNECRO #59 XYZ ", second) != std::string_view::npos);
        OA_CHECK(log.find("LIVE slot ", second + 1) == std::string_view::npos);
        OA_CHECK(log.find("Skirmish battle at tick 1,", second) != std::string_view::npos);

        std::istringstream roster{std::string(log.substr(first))};
        std::string line, slot, selections;
        roster >> line >> line >> slot;
        while (std::getline(roster, line))
            if (line.starts_with("Selected "))
                selections += line + '\n';
        const std::string empty = "Selected local units: 0.\n";
        const std::string king = "Selected local units: 1.\nSelected slot " + slot + "\n";
        if (again)
            OA_CHECK(selections == empty);
        else {
            const auto squads = king + king + empty + king;
            const auto filters = empty + king + empty + king + empty + king;
            if (selections != squads + filters)
                std::fprintf(stderr, "Unexpected selections:\n%s", selections.c_str());
            OA_CHECK(selections == squads + filters);
        }
    };
    if (retry == std::string::npos)
        return;
    check_commanders(report.substr(first, retry - first), false);
    check_commanders(report.substr(retry), true);
    OA_CHECK(report.find("OA screen mainmenu1", retry) != std::string::npos);
}

// Reference cases, generated: set wgszyrxjwt, 4 cases. Do not edit by hand.
enum StagesBuffer : int8_t { stages_load };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StagesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StagesCase {
    const char* name{};
    uint8_t load_percent[9]{};
    StagesRef match{};
    int32_t result{};
};

inline constexpr StagesCase stages_cases[] = {
    {"terrain", {0u, 0u, 0u, 100u, 100u, 100u, 0u, 0u, 0u}, {-1, 939432496}, 41},
    {"units", {0u, 0u, 0u, 100u, 100u, 100u, 100u, 0u, 0u}, {-1, 939432496}, 58},
    {"features", {0u, 0u, 0u, 100u, 100u, 100u, 100u, 100u, 0u}, {-1, 939432496}, 66},
    {"movement", {0u, 0u, 0u, 100u, 100u, 100u, 100u, 100u, 100u}, {-1, 939432496}, 75},
};
// End of reference cases wgszyrxjwt.

/// Exercise an empty dialog and one whose progress bar crosses the left
/// edge. Only a temporary copy of the layout changes.
void loading_edges(
    oa::AssetStore& assets,
    const std::vector<oa::DiscoveredArchive>& archives,
    const oa::kingdoms::app::InterfaceLabels& labels
) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-load");
    std::filesystem::create_directory(scratch / "guis");
    std::ofstream(scratch / "guis" / "LoadScreen.gui") << " ";
    oa::AssetStore empty(scratch);
    oa::kingdoms::present::surface::Frame target(640, 480);
    try {
        oa::kingdoms::app::LoadDialog missing(empty, labels, target, "Map", 2);
        OA_CHECK(false);
    } catch (const std::runtime_error& problem) {
        OA_CHECK(std::string_view(problem.what()) == "Could not read the loading screen.");
    }

    auto file = assets.read("guis/LoadScreen.gui");
    auto parsed = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}
    );
    if (!parsed.ok()) {
        OA_CHECK(false);
        return;
    }
    int row = -1;
    auto move_bar = [&](auto& visit, oa::formats::gui::Widget& widget) -> void {
        if (widget.name.text == "MainProgress") {
            widget.x = -1;
            row = widget.y;
        }
        for (auto& child : widget.children)
            visit(visit, child);
    };
    for (auto& root : parsed.value->roots)
        move_bar(move_bar, root);
    if (row < 0 || row >= target.height()) {
        OA_CHECK(false);
        return;
    }
    {
        std::ofstream copy(scratch / "guis" / "LoadScreen.gui", std::ios::binary);
        for (const auto& token : oa::formats::gui::tokens(*parsed.value))
            copy << token << ' ';
    }
    oa::AssetStore overlay(scratch);
    for (const auto& archive : archives)
        if (archive.mounted)
            overlay.mount(archive.path);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::app::LoadDialog dialog(overlay, labels, target, "Map", 2);
    dialog.update(*game, {.map = 100, .terrain = 100, .map_data = 100});
    const auto* pixels = target.pixels() + row * target.stride();
    OA_CHECK(pixels[0] == pixels[25] && pixels[1] == pixels[25]);
    std::filesystem::remove_all(scratch);
}

/// The application draws the installed dialog, controls and animation together.
void loading_panel(const std::filesystem::path& folder, const std::filesystem::path& directory) {
    namespace video = oa::kingdoms::media::video;
    using oa::kingdoms::present::surface::Frame;
    oa::AssetStore assets(folder);
    const auto archives = assets.discover(oa::kingdoms_discovery_plan());
    oa::kingdoms::app::InterfaceLabels labels{};
    labels.load(assets, nullptr);
    loading_edges(assets, archives, labels);
    Frame frame(640, 480);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::app::LoadDialog owner(assets, labels, frame, "Abnar's Terrace", 2);
    OA_CHECK(owner.screen.movie_frames == 234);
    OA_CHECK(owner.screen.movie.locked == 168 && owner.screen.movie.lock_arg == 46);
    Frame first(640, 480);
    // The four installed-length seeks checked in the movie test.
    constexpr uint32_t next[] = {95, 135, 154, 175};
    static_assert(std::size(next) == std::size(stages_cases));
    for (size_t i = 0; i < std::size(stages_cases); ++i) {
        const auto& stage = stages_cases[i];
        const auto& marks = stage.load_percent;
        game->start_percent = marks[0];
        game->load_percent = marks[2];
        owner.update(*game, {marks[1], marks[3], marks[4], marks[5], marks[6], marks[7], marks[8]});
        OA_CHECK(owner.percent == stage.result);
        OA_CHECK(owner.picture.index + 1 == (i == 0 ? 1u : next[i - 1]));
        OA_CHECK(owner.storage.movie.frame == next[i]);
        if (i == 0)
            first = frame;
    }
    OA_CHECK(first.pixels()[0] != 0 || first.pixels()[100 * first.stride() + 100] != 0);
    const auto changed = [&](int x, int y, int width, int height) {
        for (int row = y; row < y + height; ++row) {
            const auto offset = row * frame.stride() + x;
            if (!std::equal(
                    first.pixels() + offset,
                    first.pixels() + offset + width,
                    frame.pixels() + offset
                ))
                return true;
        }
        return false;
    };
    OA_CHECK(changed(168, 46, 422, 351));
    OA_CHECK(changed(17, 422, 490, 20));
    OA_CHECK(changed(520, 422, 94, 20));
    OA_CHECK(changed(19, 444, 597, 10));
    OA_CHECK(!changed(401, 4, 227, 20));
    // Take the picture from actual map setup, after closing its dialog.
    oa::kingdoms::app::Runtime setup;
    setup.folder = folder;
    setup.headless = true;
    setup.terrain_map = "Abnar's Terrace";
    setup.match_ticks = 0;
    auto hooks = setup.game_hooks();
    if (!hooks.create(hooks.context) || !setup.frame) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(
        setup.terrain_report.find("Loading screen: 41% to 75%, movie picture 154 of 234\n") !=
        std::string::npos
    );
    OA_CHECK(setup.frame->width() == 640 && setup.frame->height() == 480);
    OA_CHECK(
        std::equal(
            frame.pixels(),
            frame.pixels() + frame.pixel_count(),
            setup.frame->pixels(),
            setup.frame->pixels() + setup.frame->pixel_count()
        )
    );
    oa::test::capture_kingdoms_frame(
        directory, "x_loadscreen_movie", video::load_screen_movie, owner.picture.index, *setup.frame
    );
}

/// Start both installed menus through the same shell callbacks as the game.
/// The final victory always selects the later menu and makes it interactive.
void movie_handoffs(const std::filesystem::path& folder, const std::filesystem::path& captures) {
    namespace app = oa::kingdoms::app;
    namespace movies = oa::kingdoms::ui::screens_movies;
    std::vector<uint16_t> main_picture;
    for (bool earlier : {false, true}) {
        app::Runtime run;
        run.folder = folder;
        run.headless = true;
        run.skip_intro = true;
        run.script.earlier_menu = earlier;
        auto hooks = run.game_hooks();
        if (!hooks.create(hooks.context)) {
            OA_CHECK(false);
            return;
        }
        const auto pixels = [&] {
            const auto* data = run.frame->pixels();
            return std::vector<uint16_t>(data, data + run.frame->pixel_count());
        };
        if (earlier)
            OA_CHECK(pixels() != main_picture);
        else
            main_picture = pixels();
        auto& cinema = run.cinema;
        auto screens = cinema.screens(*run.store);
        const app::MenuEvent escape{app::MenuEvent::Kind::key, 0, 0, app::menu_keys::escape};
        if (!earlier) {
            cinema.input.push_back(escape);
            OA_CHECK(screens.video_play_bink(movies::first_time_movie) == 2);
            OA_CHECK(cinema.film == "Boneyards\\Metagame\\FTUIMovie.bik");
        }
        // Leave one menu under a pause panel and one with a button held down.
        if (earlier)
            cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, app::menu_keys::f2});
        else
            cinema.input.push_back({app::MenuEvent::Kind::press, 87, 432});
        OA_CHECK(hooks.receive_input(hooks.context));
        OA_CHECK(bool(run.covered_menu) == earlier);
        run.changed = false;
        // The results owner selects the final-win branch. Use the installed
        // panel and its real button activation at that boundary.
        const auto file = run.store->read("guis/victoryara.gui");
        const auto victory = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}
        );
        OA_CHECK(victory.ok() && !victory.value->roots.empty());
        if (!victory.ok() || victory.value->roots.empty())
            return;
        app::MenuInput result(victory.value->roots.front());
        (void)result.handle({app::MenuEvent::Kind::press, 553, 432});
        OA_CHECK(result.take_choice().empty());
        (void)result.handle({app::MenuEvent::Kind::release, 553, 432});
        const auto choice = result.take_choice();
        OA_CHECK(choice == "Proceed");
        oa::kingdoms::KingdomsWindow panel{};
        cinema.input.push_back(escape);
        if (choice == "Proceed")
            screens.video_play_end_movie(panel);
        OA_CHECK(cinema.film == "Movies\\Victory.bik");
        OA_CHECK(panel.close == 1 && run.changed && !run.script.earlier_menu);
        OA_CHECK(run.overlay.screen().id == std::string_view("mainmenu1"));
        OA_CHECK(!run.covered_menu);
        OA_CHECK(run.background == "anims/TitleScreen.jpg");
        OA_CHECK(pixels() == main_picture);
        if (earlier)
            oa::test::capture_kingdoms_frame(
                captures, "mainmenu1", "MainMenu1.gui after Victory", 0, *run.frame
            );
        cinema.input.push_back({app::MenuEvent::Kind::release, 87, 432});
        OA_CHECK(hooks.receive_input(hooks.context));
        cinema.input.push_back({app::MenuEvent::Kind::press, 87, 432});
        cinema.input.push_back({app::MenuEvent::Kind::release, 87, 432});
        OA_CHECK(!hooks.receive_input(hooks.context));
        OA_CHECK(run.menu->quit());
    }
}

#ifdef OA_KINGDOMS_TEST_WINDOW
/// Observe the menu's stream separately from the movie soundtrack.
struct MenuMusic : oa::audio::OutputStream {
    std::string events{};

    bool put(const void*, int32_t) override { return false; }

    bool flush() override { return true; }

    int32_t queued_bytes() override { return 0; }

    int32_t available_bytes() override { return 0; }

    void clear() override {}

    bool set_gain(float) override { return true; }

    bool pause() override {
        events += "pause ";
        return true;
    }

    bool resume() override {
        events += "resume";
        return true;
    }

    void lock() override {}

    void unlock() override {}
};

// Count attempts to play the first Credits packet. Never open a real device.
struct MovieAudio final : oa::audio::SoundOutput {
    unsigned starts{};
    unsigned stops{};
    unsigned packets{};
    unsigned resumes{};
    bool available{};

    struct Track final : MenuMusic {
        MovieAudio& device;

        explicit Track(MovieAudio& output) : device(output) {}

        bool resume() override {
            ++device.resumes;
            return true;
        }

        bool put(const void* samples, int32_t size) override {
            OA_CHECK(samples && size > 0);
            ++device.packets;
            return true;
        }
    };

    bool start(std::string&) override {
        ++starts;
        return available;
    }

    void stop() override { ++stops; }

    bool started() const override { return starts > stops && available; }

    std::unique_ptr<oa::audio::OutputStream> open_stream(
        const oa::audio::StreamFormat&, oa::audio::StreamFeed feed, void*, std::string&
    ) override {
        // Effects and music pull from their own feeds. Only movies push decoded packets.
        if (feed)
            return std::make_unique<MenuMusic>();
        return std::make_unique<Track>(*this);
    }

    std::string driver_name() const override { return {}; }

    std::string last_error() const override { return {}; }
};

/// Queue a period after the first visible picture. Read the texture back without
/// uploading the canvas again, so clearing memory alone would fail.
void period_clears_movie(const std::filesystem::path& folder, const std::filesystem::path& dir) {
    namespace app = oa::kingdoms::app;
    namespace movies = oa::kingdoms::ui::screens_movies;

    struct Playback : app::Cinema {
        decltype(movies::MovieHooks::present) display{};
        unsigned visible{};
    } host;

    app::Window window;
    window.open("Credits", 640, 480);
    MenuMusic music;
    host.music = &music;
    host.window = &window;
    host.muted = true;
    oa::AssetStore assets(folder);
    assets.discover(oa::kingdoms_discovery_plan());
    auto screens = host.screens(assets);
    host.display = screens.hooks.present;
    screens.hooks.present = [](void* p,
                               std::string_view name,
                               const oa::kingdoms::present::surface::Frame& frame,
                               const oa::formats::bink::Frame& picture) {
        auto& cinema = *static_cast<Playback*>(static_cast<app::Cinema*>(p));
        OA_CHECK(static_cast<MenuMusic*>(cinema.music)->events == "pause ");
        cinema.display(p, name, frame, picture);
        if (std::any_of(
                frame.pixels(),
                frame.pixels() + frame.pixel_count(),
                [](uint16_t pixel) { return pixel != 0; }
            ) &&
            ++cinema.visible == 1) {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_PERIOD;
            OA_CHECK(SDL_PushEvent(&key));
            key.key.mod = SDL_KMOD_ALT;
            key.key.key = SDLK_F3;
            OA_CHECK(SDL_PushEvent(&key));
        }
    };
    screens.video_play_menu_movie();
    OA_CHECK(host.player.result == 2);
    OA_CHECK(music.events == "pause resume");
    OA_CHECK(host.visible == 1 && !host.failure);
    OA_CHECK(screens.hooks.poll(&host) == movies::Event::system_key);
    const auto path = dir / "after-period.ppm";
    host.canvas.fill(0x7fff);
    window.present(host.canvas, false, &path);
    std::ifstream file(path, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), {}};
    OA_CHECK(bytes.ends_with(std::string(640 * 480 * 3, '\0')));
}
#endif

/// An enabled logo returns to the installed menu. Press Credits, skip with
/// a character, then activate Exit on that same menu.
void movies_return_to_menu(const std::filesystem::path& folder) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-cinema");
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.headless = true;
#ifdef OA_KINGDOMS_TEST_WINDOW
    // Headless playback on the requested dummy driver still skips movie packets.
    MovieAudio device;
    oa::audio::set_sound_output(&device);
    launch.mute = false;
#endif
    launch.input_events = scratch / "movies.json";
    launch.frame_limit = 3;
    // If the period is lost, the movie consumes Exit. Escape after that
    // click keeps even a broken run from waiting through the whole film.
    std::ofstream(launch.input_events) << R"({"steps":[
        {"frame":1,"events":[{"kind":"button_down","x":159,"y":107},{"kind":"button_up"},
          {"kind":"key_down","scancode":55,"keycode":46},
          {"kind":"button_down","x":87,"y":432},{"kind":"button_up"},
          {"kind":"key_down","scancode":41,"keycode":27}]}
    ]})";
    std::ostringstream output;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    const auto status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    OA_CHECK(output.str().find("The intro is not played.") == std::string::npos);
    OA_CHECK(output.str().ends_with(
        "Movies\\logo.bik finished. MainMenu1.gui\n"
        "Movies\\Credits.bik finished. MainMenu1.gui\n"
        "Exit was clicked: the game ends.\n"
    ));
#ifdef OA_KINGDOMS_TEST_WINDOW
    OA_CHECK(device.starts == 1 && device.packets == 0);
    period_clears_movie(folder, scratch);
    // The first Credits picture has sound. Check the mute switch, an
    // unavailable device and then an accepting stream on the dummy window.
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    facts.input_events = launch.input_events;
    facts.frame_limit = launch.frame_limit;
    const std::string options[] = {"--skip-intro", "--mute"};
    facts.command_words = options;
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts) == 0);
    OA_CHECK(device.starts == 1 && device.packets == 0);
    facts.command_words = std::span(options).first(1);
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts) == 0);
    OA_CHECK(device.starts == 2 && device.packets == 0);
    device.available = true;
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts) == 0);
    // The session and music both release their output. Credits borrows the session.
    OA_CHECK(device.starts == 4 && device.stops == 2);
    OA_CHECK(device.resumes == 1 && device.packets == 1);
    oa::audio::set_sound_output(nullptr);
#endif
    std::filesystem::remove_all(scratch);
}

/// Replay a returning player's chapter through the menu and battle. The initial
/// page is a fixture. Only the battle result may advance it during the run.
void replay_chapter(const std::filesystem::path& folder, char** args) {
    namespace app = oa::kingdoms::app;
    app::Runtime run;
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.cinema.muted = true;
    run.seed = 7;
    const auto page = static_cast<uint32_t>(std::stoul(args[1]));
    const auto profile = std::make_pair(std::string("Walk"), std::string(args[0]));
    run.progress[profile] = page;
    std::ifstream input(args[2]);
    run.script = app::read_input_script(std::string(std::istreambuf_iterator<char>(input), {}));
    OA_CHECK(run.script.problem.empty() && !run.script.steps.empty());
    if (!run.script.problem.empty() || run.script.steps.empty())
        return;
    run.frame_limit = run.script.steps.back().frame;
    if (std::string_view(args[3]) != "live")
        run.match_ticks = std::stoul(args[3]);
    if (std::string_view(args[4]) != "-")
        run.snapshot = args[4];
    oa::app::GameSession session;
    const bool started = session.start(run.game_hooks());
    OA_CHECK(started);
    if (!started)
        std::cerr << run.problem << '\n';
    else
        session.drive();
    OA_CHECK(run.reported && !run.failed && run.match_completed);
    std::cout << "Playable through chapter " << run.progress.at(profile) << ".\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 9 && std::string_view(argv[1]) == "--chapter" &&
        std::string_view(argv[7]) == "--skip-intro" && std::string_view(argv[8]) == "--mute") {
        replay_chapter(oa::test::require_kingdoms_game_directory("chapter replay"), argv + 2);
        return oa::test::check_exit_status();
    }
    const auto installed = oa::test::kingdoms_game_directory();
    std::mt19937 generator{std::random_device{}()};
    std::uniform_int_distribution<unsigned> values;
    const auto root = std::filesystem::temp_directory_path();
    std::filesystem::path folder;
    bool created = false;
    for (int attempt = 0; attempt < 100; ++attempt) {
        folder = root / ("oa-kingdoms-data-" + std::to_string(values(generator)));
        if (std::filesystem::create_directory(folder)) {
            created = true;
            break;
        }
    }
    OA_CHECK(created);
    if (!created)
        return oa::test::check_exit_status();
    if (installed.empty()) {
        if (oa::test::kingdoms_game_data_required())
            (void)oa::test::require_kingdoms_game_directory("the Kingdoms main menu");
        const auto bytes = oa::kingdoms::app::stand_in::archive();
        {
            std::ofstream out(folder / "data.hpi", std::ios::binary);
            out.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        }
        std::string err;
        const std::string report = run_installed({.folder = folder, .headless = true}, 1, err);
        std::error_code error;
        std::filesystem::remove_all(folder, error);
        if (!report.empty() || err != "The main menu names no background picture.\n")
            std::fprintf(stderr, "stand-in report:\n%s%s", report.c_str(), err.c_str());
        OA_CHECK(report.empty());
        OA_CHECK(err == "The main menu names no background picture.\n");
        return oa::test::check_exit_status();
    }
    check_skirmish_start(installed, folder);
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    movies_return_to_menu(installed);
    const auto directory = argc == 3 && std::string_view(argv[1]) == "--capture"
                               ? std::filesystem::path(argv[2])
                               : std::filesystem::path{};
    movie_handoffs(installed, directory);
    loading_panel(installed, directory);
    const std::string expected = std::string(kName) + kInstalledArchives + kMenu;
    std::string err;
    const std::string report =
        run_installed({.folder = installed, .headless = true, .skip_intro = true}, 0, err);
    if (report != expected || !err.empty())
        std::fprintf(stderr, "report:\n%s%s", report.c_str(), err.c_str());
    OA_CHECK(err.empty());
    OA_CHECK(report == expected);
    const std::string from_environment = run_from_environment();
    if (from_environment != expected)
        std::fprintf(stderr, "environment report:\n%s", from_environment.c_str());
    OA_CHECK(from_environment == expected);
    return oa::test::check_exit_status();
}
