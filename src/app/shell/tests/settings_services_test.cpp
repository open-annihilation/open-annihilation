// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings' servers (settings_services.hpp) over a program made up here:
// an EngineServices bound to them as every game binds it, a GameSurface that
// writes down what it is told, and a host that keeps the settings in effect,
// the preferences and the rows it is asked for. A change applies at once and
// is not stored, Cancel puts back what the dialog opened with, OK keeps and
// stores, a save that fails is reported, and each of the six shared rows the
// servers own reaches its row of the host.
#include "oa/app/shell/settings_services.hpp"

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace settings = oa::ui::engine_settings;

using Calls = std::vector<std::string>;

/// A program that keeps what the servers ask it to keep and writes down the
/// rows it is asked for.
struct World {
    settings::EngineSettings current{};         ///< the settings in effect
    oa::platform::preferences::Values values{}; ///< the preferences
    Calls calls{};                              ///< each row asked for, in order
    uint32_t frame_rate{};                      ///< where the loop reads the frame rate
    bool rate_given{};                          ///< the command line gave the frame rate
    bool own_profile{true};                     ///< the preferences are the player's own
    bool left_click{true};                      ///< the game's own note of the left button
    bool stats_shown{};                         ///< the frame statistics show
    std::optional<std::string> write_failure{}; ///< why the preferences cannot be written
    int writes{};                               ///< how often the preferences were written
    settings::ScreenSize window{800, 600};      ///< the window's own size
    SettingsServices services;                  ///< the servers under test

    /// Makes the world, its servers over what it gives them.
    World() : services(host()) {}

    /// Returns the world a context is.
    ///
    /// @param context SettingsHost::context or EngineServices::context
    /// @return the world
    static World& of(void* context) { return *static_cast<World*>(context); }

    /// Returns the servers of a context, as bind_settings_services asks.
    ///
    /// @param context EngineServices::context
    /// @return the servers
    static SettingsServices& servers(void* context) { return of(context).services; }

    /// Writes a row down.
    ///
    /// @param context the world
    /// @param call the row and its values
    static void note(void* context, std::string call) {
        of(context).calls.push_back(std::move(call));
    }

    /// Returns the engine's record, its Settings members the servers'.
    ///
    /// @return the record
    [[nodiscard]] EngineServices engine() {
        EngineServices made;
        made.context = this;
        bind_settings_services<&World::servers>(made);
        return made;
    }

    /// Returns a game that writes down the step it is told.
    ///
    /// @return the record
    [[nodiscard]] GameSurface game() {
        GameSurface made;
        made.context = this;
        made.apply_game_rows = [](void* context,
                                  const settings::EngineSettings& /*before*/,
                                  const settings::EngineSettings& chosen,
                                  SettingsStep step) {
            note(
                context,
                "game " + std::to_string(chosen.max_frame_rate) + " " +
                    std::to_string(static_cast<int>(step))
            );
        };
        return made;
    }

    /// Returns what this program gives the servers.
    ///
    /// @return the record
    [[nodiscard]] SettingsHost host() {
        SettingsHost made;
        made.context = this;
        made.settings = [](void* context) { return &of(context).current; };
        made.preferences = [](void* context) { return &of(context).values; };
        made.write_preferences = [](void* context) {
            ++of(context).writes;
            return of(context).write_failure;
        };
        made.inputs = [](void* context) {
            settings::Inputs inputs;
            inputs.players_own_profile = of(context).own_profile;
            return inputs;
        };
        made.engine = [](void* context) { return of(context).engine(); };
        made.game = [](void* context) { return of(context).game(); };
        made.left_click_orders = [](void* context) { return of(context).left_click; };
        made.frame_stats_shown = [](void* context) { return of(context).stats_shown; };
        // The command line holds the frame statistics for this run.
        made.run_held_keys = [](void* /*context*/) {
            return std::vector<std::string>{std::string(settings::key::frame_stats)};
        };
        made.version = [](void* /*context*/) { return std::string_view("v-test"); };
        made.screen_sizes = [](void* context,
                               std::vector<settings::ScreenSize>& offered,
                               std::optional<settings::ScreenSize>& window) {
            offered = {{640, 480}, {800, 600}, {1024, 768}};
            window = of(context).window;
        };
        made.apply_screen_size = [](void* context, settings::ScreenSize size) {
            note(
                context, "screen " + std::to_string(size.width) + "x" + std::to_string(size.height)
            );
        };
        made.tell_player = [](void* context, std::string_view text) {
            note(context, "tell " + std::string(text));
        };
        made.keep_rows = [](void* context,
                            settings::Dialog& /*dialog*/,
                            const settings::EngineSettings& /*chosen*/,
                            KeepMoment moment) {
            note(context, "keep-rows " + std::to_string(static_cast<int>(moment)));
        };
        made.open_folder = [](void* context, const std::filesystem::path& folder) {
            note(context, "folder " + folder.generic_string());
            FolderOpening opening;
            opening.opened = true;
            return opening;
        };
        // The six shared rows.
        made.max_frame_rate_given = [](void* context) { return of(context).rate_given; };
        made.max_frame_rate = [](void* context) { return &of(context).frame_rate; };
        made.apply_render_tier = [](void* context,
                                    settings::Renderer renderer,
                                    settings::HardwareAcceleration acceleration) {
            note(
                context,
                "tier " + std::to_string(static_cast<int>(renderer)) + " " +
                    std::to_string(static_cast<int>(acceleration))
            );
        };
        made.apply_output_mode = [](void* context,
                                    settings::MenuScaling menu,
                                    bool hud_scaled,
                                    bool menu_moved,
                                    bool hud_moved) {
            note(
                context,
                "output " + std::to_string(static_cast<int>(menu)) + " " +
                    std::to_string(hud_scaled) + " " + std::to_string(menu_moved) + " " +
                    std::to_string(hud_moved)
            );
        };
        made.show_frame_stats = [](void* context, bool shown) {
            note(context, "stats " + std::to_string(shown));
        };
        made.write_graphics_card = [](void* context, settings::GraphicsCard card) {
            note(context, "card " + std::to_string(static_cast<int>(card)));
        };
        made.apply_game_files_backups = [](void* context, bool backed_up) {
            note(context, "backups " + std::to_string(backed_up));
        };
        return made;
    }

    /// Opens a dialog on the settings in effect, as the layer does: the
    /// settings taken live, the opening facts, then the rows.
    ///
    /// @param[out] dialog the dialog
    void open(settings::Dialog& dialog) {
        const EngineServices record = engine();
        const settings::EngineSettings& opened = *record.settings_taken_live(this);
        SettingsOpening opening;
        record.settings_opening(this, opening);
        settings::open_dialog(
            dialog, opened, opening.defaults, settings::Locks{}, opening.version, opening.page
        );
        record.fill_settings(this, dialog);
        record.finish_filling_settings(this, dialog);
    }

    /// Returns a preference, or "(none)" when the key is absent.
    ///
    /// @param key the key
    /// @return the value stored
    [[nodiscard]] std::string stored(std::string_view key) const {
        const auto found = values.find(std::string(key));
        return found == values.end() ? std::string("(none)") : found->second;
    }
};

/// A change of the open dialog is in effect at once, the game is told it
/// was a change, and nothing is stored. A Screen size waits for OK.
void check_a_change_applies_live() {
    World world;
    const EngineServices engine = world.engine();
    settings::Dialog dialog;
    world.open(dialog);
    dialog.chosen.max_frame_rate = 60;
    dialog.chosen.screen_size = {1024, 768};
    engine.apply_changed_settings(&world, dialog);
    OA_CHECK(world.current.max_frame_rate == 60);
    OA_CHECK(world.frame_rate == 60);
    OA_CHECK(world.current.screen_size == dialog.opened.screen_size);
    OA_CHECK(world.calls == Calls{"game 60 1"});
    OA_CHECK(world.values.empty());
    OA_CHECK(world.writes == 0);
}

/// Cancel puts the settings the dialog opened with back in effect, tells
/// the game a change, and stores nothing.
void check_cancel_puts_back() {
    World world;
    const EngineServices engine = world.engine();
    settings::Dialog dialog;
    world.open(dialog);
    dialog.chosen.max_frame_rate = 60;
    dialog.chosen.frame_stats = true;
    engine.apply_changed_settings(&world, dialog);
    OA_CHECK(world.frame_rate == 60);
    world.calls.clear();
    engine.put_back_settings(&world, dialog);
    OA_CHECK(world.current.max_frame_rate == 120);
    OA_CHECK(world.frame_rate == 120);
    OA_CHECK(!world.current.frame_stats);
    OA_CHECK(world.calls == Calls({"stats 0", "game 120 1"}));
    OA_CHECK(world.values.empty());
    OA_CHECK(world.writes == 0);
}

/// OK puts the choice in effect, tells the game it is kept, stores it and
/// writes the preferences once. The host's rows act at their three moments,
/// around the apply step and the save. A Screen size that moved is handed
/// back for the layer to apply once the dialog has gone, and a key the
/// command line holds is in effect but left as the file had it.
void check_ok_keeps() {
    World world;
    const EngineServices engine = world.engine();
    settings::Dialog dialog;
    world.open(dialog);
    dialog.chosen.max_frame_rate = 60;
    dialog.chosen.frame_stats = true;
    dialog.chosen.screen_size = {1024, 768};
    const KeptSettings kept = engine.keep_settings(&world, dialog);
    OA_CHECK(world.current.max_frame_rate == 60);
    OA_CHECK(world.current.frame_stats);
    OA_CHECK(world.frame_rate == 60);
    OA_CHECK(
        world.calls == Calls({"keep-rows 0", "stats 1", "game 60 3", "keep-rows 1", "keep-rows 2"})
    );
    OA_CHECK(world.stored(settings::key::max_frame_rate) == "60");
    OA_CHECK(world.stored(settings::key::screen_size) == "1024x768");
    OA_CHECK(world.stored(settings::key::frame_stats) == "(none)");
    OA_CHECK(world.writes == 1);
    OA_CHECK(!kept.failure.has_value());
    const settings::ScreenSize moved_to{1024, 768};
    OA_CHECK(kept.screen_size.has_value() && *kept.screen_size == moved_to);
    // The layer applies the size it was handed.
    world.calls.clear();
    engine.apply_screen_size(&world, *kept.screen_size);
    OA_CHECK(world.calls == Calls{"screen 1024x768"});
    // A dialog that opened at the window's own size keeps the size it shows
    // when nothing moved it.
    World unmoved;
    settings::Dialog second;
    unmoved.open(second);
    const KeptSettings same = unmoved.engine().keep_settings(&unmoved, second);
    OA_CHECK(!same.screen_size.has_value());
}

/// The file a save writes, byte for byte: what was changed under the names
/// Total Annihilation keeps it, every other entry as it was, and no entry for
/// a setting Restore defaults put back.
void check_the_file_written() {
    namespace prefs = oa::platform::preferences;
    const auto file = oa::test::make_scratch_directory("settings-services-file") / "p.conf";
    const auto written = [&file](const World& world) {
        prefs::save(file, world.values);
        std::ifstream stream(file, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>(stream), {}};
    };
    World world;
    world.values = {
        {"open-annihilation.kingdoms.developer-mode", "1"},
        {"open-annihilation.kingdoms.path-search-nodes", "4000"},
        {"open-annihilation.modern-fonts", "0"},
        {"open-annihilation.mod-directory", "/mods/one"},
        {"open-annihilation.path-search-nodes", "20000"},
        {"open-annihilation.renderer", "software"},
        {"open-annihilation.unknown", "kept"},
    };
    world.current = settings::read_settings(world.values, {}, false);
    const auto keep = [&world, &written](auto change) {
        settings::Dialog dialog;
        world.open(dialog);
        change(dialog);
        OA_CHECK(!world.engine().keep_settings(&world, dialog).failure);
        return written(world);
    };
    const auto same = [](const std::string& held, std::string_view expected) {
        const auto whole = "open-annihilation-preferences 1\n" + std::string(expected);
        OA_CHECK(held == whole);
        if (held != whole)
            std::fprintf(stderr, "The preferences hold\n%s", held.c_str());
    };
    same(keep([](settings::Dialog&) {}), R"("open-annihilation.kingdoms.developer-mode" "1"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.mod-directory" "/mods/one"
"open-annihilation.modern-fonts" "0"
"open-annihilation.path-search-nodes" "20000"
"open-annihilation.renderer" "software"
"open-annihilation.unknown" "kept"
)");
    same(
        keep([](settings::Dialog& dialog) {
            dialog.chosen.path_search_nodes = 5000;
            dialog.chosen.enhanced_mode = true;
            dialog.chosen.developer_mode = true;
            dialog.chosen.modern_fonts = true;
            dialog.chosen.mod_folder = "/mods/two";
            dialog.chosen.max_frame_rate = 60;
        }),
        R"("open-annihilation.developer-mode" "1"
"open-annihilation.enhanced-mode" "1"
"open-annihilation.kingdoms.developer-mode" "1"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.max-fps" "60"
"open-annihilation.mod-directory" "/mods/two"
"open-annihilation.modern-fonts" "1"
"open-annihilation.path-search-nodes" "5000"
"open-annihilation.renderer" "software"
"open-annihilation.unknown" "kept"
)"
    );
    same(
        keep([](settings::Dialog& dialog) {
            dialog.chosen = dialog.defaults;
            dialog.restored = true;
        }),
        R"("open-annihilation.kingdoms.developer-mode" "1"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.unknown" "kept"
)"
    );
}

/// A save that fails is handed back, still in effect, and the player is
/// told in the engine's words.
void check_a_failed_save() {
    World world;
    world.write_failure = "the disk is full";
    const EngineServices engine = world.engine();
    settings::Dialog dialog;
    world.open(dialog);
    dialog.chosen.max_frame_rate = 60;
    const KeptSettings kept = engine.keep_settings(&world, dialog);
    OA_CHECK(kept.failure.has_value() && *kept.failure == "the disk is full");
    OA_CHECK(world.current.max_frame_rate == 60);
    world.calls.clear();
    engine.report_failed_save(&world, *kept.failure);
    OA_CHECK(world.calls == Calls{"tell Settings were not saved."});
}

/// Each of the six shared rows the servers own reaches the host's row with
/// the value chosen, through the apply step, and a row that did not move is
/// left alone.
void check_the_six_rows() {
    World world;
    settings::EngineSettings chosen = world.current;
    // Nothing moved: only the frame rate, which applies every time.
    world.services.apply(chosen, SettingsStep::changed);
    OA_CHECK(world.frame_rate == 120);
    OA_CHECK(world.calls == Calls{"game 120 1"});
    world.calls.clear();
    chosen.max_frame_rate = 75;
    chosen.renderer = settings::Renderer::full_3d;
    chosen.hardware_acceleration = settings::HardwareAcceleration::full;
    chosen.menu_scaling = settings::MenuScaling::whole_steps;
    chosen.hud_scaling = false;
    chosen.frame_stats = true;
    chosen.graphics_card = settings::GraphicsCard::high_performance;
    chosen.game_files_backed_up = true;
    world.services.apply(chosen, SettingsStep::changed);
    OA_CHECK(world.frame_rate == 75);
    OA_CHECK(
        world.calls ==
        Calls({"card 2", "stats 1", "tier 2 2", "output 1 0 1 1", "backups 1", "game 75 1"})
    );
    // A frame rate the command line gave holds whatever the setting is.
    world.calls.clear();
    world.rate_given = true;
    chosen.max_frame_rate = 30;
    world.services.apply(chosen, SettingsStep::changed);
    OA_CHECK(world.frame_rate == 75);
    OA_CHECK(world.current.max_frame_rate == 30);
    // The system's record of the card is the player's own: a run on another
    // preferences file leaves it.
    world.calls.clear();
    world.own_profile = false;
    chosen.graphics_card = settings::GraphicsCard::power_saving;
    world.services.apply(chosen, SettingsStep::changed);
    OA_CHECK(world.calls == Calls{"game 30 1"});
}

/// What the layer reads between dialogs: the left button as the game keeps
/// it, the frame statistics as they show, where Settings was left, and a
/// folder shown through the host.
void check_what_the_layer_reads() {
    World world;
    const EngineServices engine = world.engine();
    world.current.left_click_orders = true;
    world.left_click = false;
    OA_CHECK(!engine.settings_in_effect(&world)->left_click_orders);
    OA_CHECK(world.current.left_click_orders);
    world.stats_shown = true;
    OA_CHECK(engine.settings_taken_live(&world)->frame_stats);
    engine.note_settings_left(&world, settings::Page::graphics, settings::DeveloperList{});
    SettingsOpening opening;
    engine.settings_opening(&world, opening);
    OA_CHECK(opening.page == settings::Page::graphics);
    OA_CHECK(opening.developer.has_value());
    OA_CHECK(opening.version == "v-test");
    const FolderOpening shown = engine.open_folder(&world, "player/saves");
    OA_CHECK(shown.opened);
    OA_CHECK(world.calls == Calls{"folder player/saves"});
    // The dialog opens at the window's own size.
    settings::Dialog dialog;
    world.open(dialog);
    const settings::ScreenSize window_size{800, 600};
    OA_CHECK(dialog.window_screen_size.has_value() && *dialog.window_screen_size == window_size);
}

/// A host that gives only the settings still serves every member: nothing
/// is stored, no row is asked for, and the settings in effect follow.
void check_a_bare_host() {
    settings::EngineSettings current;
    SettingsHost host;
    host.context = &current;
    host.settings = [](void* context) { return static_cast<settings::EngineSettings*>(context); };
    SettingsServices services(host);
    settings::Dialog dialog;
    settings::open_dialog(dialog, current, current, settings::Locks{}, "v", settings::Page{});
    services.fill(dialog);
    dialog.chosen.max_frame_rate = 45;
    services.apply_changed(dialog);
    OA_CHECK(current.max_frame_rate == 45);
    services.put_back(dialog);
    OA_CHECK(current.max_frame_rate == 120);
    const KeptSettings kept = services.keep(dialog);
    OA_CHECK(current.max_frame_rate == 45);
    OA_CHECK(!kept.failure.has_value());
    OA_CHECK(!services.open_folder("anywhere").opened);
    OA_CHECK(!services.max_frame_rate_given());
}

} // namespace
} // namespace oa::app

int main() {
    oa::app::check_a_change_applies_live();
    oa::app::check_cancel_puts_back();
    oa::app::check_ok_keeps();
    oa::app::check_the_file_written();
    oa::app::check_a_failed_save();
    oa::app::check_the_six_rows();
    oa::app::check_what_the_layer_reads();
    oa::app::check_a_bare_host();
    return oa::test::check_exit_status();
}
