// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The servers of the Settings members of EngineServices
// (engine_services.hpp), for whichever game is running: the settings in
// effect, the open dialog's session, OK, a change that applies at once,
// Cancel, and the shared rows whose work is the program's. They hold no
// game. What they need of the program that runs them is one record,
// SettingsHost: the run's facts, and the rows whose work lies outside the
// shell. bind_settings_services fills the members of an EngineServices from
// them, the same way for every game.
#pragma once

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/languages.hpp"
#include "oa/platform/file_types.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The words a player is told when the settings could not be saved, before
/// the interface's language is applied to them.
inline constexpr std::string_view settings_not_saved_text = "Settings were not saved.";

/// The moments of OK at which the rows outside the shell act
/// (SettingsHost::keep_rows).
enum class KeepMoment : uint8_t {
    before_apply, ///< nothing is in effect yet: store what the same save writes
    before_save,  ///< the settings are in effect and the file is not written yet
    after_save    ///< the file is written, or could not be
};

/// What the settings' servers ask of the program that runs them. Every
/// function takes `context` back first. A null member is handled as its
/// comment says, so that a game gives only what it has.
struct SettingsHost {
    void* context{}; ///< passed back to every member

    // -- The settings in effect and where they are stored ----------------------

    /// Returns the settings in effect, kept where the game reads them. The
    /// servers write them. Never null, and never a null return.
    oa::ui::engine_settings::EngineSettings* (*settings)(void* context){};

    /// Returns the preferences the settings are stored in. Null, or a null
    /// return, stores nothing: OK then only puts the settings in effect.
    oa::platform::preferences::Values* (*preferences)(void* context){};

    /// Writes the preferences now, and returns why they could not be
    /// written. Null writes nothing and reports no failure.
    std::optional<std::string> (*write_preferences)(void* context){};

    /// Returns what the defaults depend on in this run. Null is Inputs'
    /// defaults.
    oa::ui::engine_settings::Inputs (*inputs)(void* context){};

    /// Returns what Restore defaults puts back. Null, or a null return, is
    /// default_settings over `inputs`.
    const oa::ui::engine_settings::EngineSettings* (*defaults)(void* context){};

    /// Returns the records the apply step takes a change through
    /// (apply_settings, settings_sink.hpp). Null applies no row: the
    /// settings in effect change and nothing follows them.
    EngineServices (*engine)(void* context){};

    /// Returns the game the apply step tells last. Null tells none.
    GameSurface (*game)(void* context){};

    /// Tells whether the left button gives orders, for a game that keeps
    /// that choice outside the settings. Null is the settings' own value.
    bool (*left_click_orders)(void* context){};

    /// Takes into the settings in effect what the game changed without the
    /// dialog. Null takes nothing.
    void (*take_live)(void* context, oa::ui::engine_settings::EngineSettings& current){};

    /// Returns the preference keys the command line set for this run. A
    /// save leaves each as the file had it. Null is none.
    std::vector<std::string> (*run_held_keys)(void* context){};

    /// Amends what the file is taken to hold before a save compares the
    /// choice with it. Null leaves it the settings the dialog opened with.
    void (*amend_stored)(void* context, oa::ui::engine_settings::EngineSettings& stored){};

    /// Writes the game's own keys that the same save stores, once the
    /// shared ones are in the preferences. Null writes none.
    void (*write_game_keys)(
        void* context,
        const oa::ui::engine_settings::EngineSettings& opened,
        const oa::ui::engine_settings::EngineSettings& chosen,
        bool restored
    ){};

    // -- What the dialog opens with ----------------------------------------------

    /// Returns where the section Settings was last left at is kept, for a
    /// program whose checks set it. Null keeps it in the servers.
    oa::ui::engine_settings::Page* (*last_page)(void* context){};

    /// Returns where Developer Mode's list as it was last left is kept.
    /// Null keeps it in the servers.
    std::optional<oa::ui::engine_settings::DeveloperList>* (*last_developer)(void* context){};

    /// Returns what the command line and the renderer hold of the settings
    /// as they are. Null holds nothing.
    oa::ui::engine_settings::GameState (*lock_state)(void* context){};

    /// Returns this build's version, as the dialog's header shows it. Null
    /// is empty.
    std::string_view (*version)(void* context){};

    /// Returns the renderer's status. Null is AccelerationStatus' default.
    oa::ui::engine_settings::AccelerationStatus (*acceleration)(void* context){};

    /// Returns the system's language. Null is none.
    const oa::data::languages::Language* (*system_language)(void* context){};

    /// Tells whether the touch controls are on. Null is false.
    bool (*touch)(void* context){};

    /// Tells whether a gamepad has sent input. Null is false.
    bool (*controller)(void* context){};

    /// Tells whether Steam Input reads the gamepad. Null is false.
    bool (*steam_input)(void* context){};

    /// Tells whether this platform brings game files in. Null is false.
    bool (*game_files_offered)(void* context){};

    /// Gives the screen sizes the display offers, and the window's own size
    /// while the game shows in a window at a size of its own. Null offers
    /// none: the dialog keeps the sizes it was made with.
    void (*screen_sizes)(
        void* context,
        std::vector<oa::ui::engine_settings::ScreenSize>& offered,
        std::optional<oa::ui::engine_settings::ScreenSize>& window
    ){};

    /// Returns the Screen size setting a size chosen is stored as. Null
    /// stores the size.
    oa::ui::engine_settings::ScreenSize (*stored_screen_size)(
        void* context, oa::ui::engine_settings::ScreenSize size
    ){};

    /// Returns the machine's graphics cards and the card the window is
    /// drawn on. Null leaves the row as the dialog has it.
    oa::ui::engine_settings::GraphicsCards (*graphics_cards)(void* context){};

    /// Returns the renderer host whose records a retry clears. Null, or a
    /// null return, has none.
    RendererHost* (*renderer_host)(void* context){};

    /// Tells whether OK may change which program opens a file type: a run
    /// that is not someone playing leaves every opener as it is. Null is
    /// false.
    bool (*openers_follow_ok)(void* context){};

    // -- The rows whose work lies outside the shell ---------------------------------

    /// Fills the rows the program keeps beside the settings, once the
    /// servers have filled theirs. Null fills none.
    void (*fill_rows)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Fills the key layout, once the file types are in. Null fills none.
    void (*fill_key_layout)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Brings the program's own rows up to date, after the servers' own,
    /// returning true when the dialog shows something else. Null changes
    /// nothing.
    bool (*refresh_rows)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Ends the work the open dialog started, waiting for it. Null has none.
    void (*end_work)(void* context){};

    /// Forgets which renderers failed in this run, as a retry asks. Null
    /// forgets nothing.
    void (*forget_render_failures)(void* context){};

    /// Stores and loads the key layout the dialog chose, when it moved.
    /// Null has no key layout.
    void (*apply_key_layout)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Follows a change that was just put in effect on the program's own
    /// rows of the open dialog. Null follows nothing.
    void (*follow_change)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Draws the team colours again after the colour vision keys moved.
    /// Null is a game that reads the colours and the screen reader from the
    /// settings in effect: their keys then change with OK alone.
    void (*apply_colour_vision)(void* context){};

    /// Acts at a moment of OK on the rows the program keeps beside the
    /// settings. Null has none.
    void (*keep_rows)(
        void* context,
        oa::ui::engine_settings::Dialog& dialog,
        const oa::ui::engine_settings::EngineSettings& chosen,
        KeepMoment moment
    ){};

    /// Applies a screen size to the game's window. Null does nothing.
    void (*apply_screen_size)(void* context, oa::ui::engine_settings::ScreenSize size){};

    /// Tells the player a line, where the game shows such lines. Null
    /// tells nothing.
    void (*tell_player)(void* context, std::string_view text){};

    /// Takes a button of the dialog whose work is the program's. Null does
    /// nothing.
    void (*take_request)(
        void* context,
        oa::ui::engine_settings::Dialog& dialog,
        oa::ui::engine_settings::DialogAction action
    ){};

    /// Shows a folder in the system's file manager, and returns why it could
    /// not. Null opens none and gives no reason.
    FolderOpening (*open_folder)(void* context, const std::filesystem::path& folder){};

    // -- The shared rows the program draws or stores ----------------------------------

    /// Tells whether the command line gave this run's maximum frame rate.
    /// Null is false.
    bool (*max_frame_rate_given)(void* context){};

    /// Returns where the run's loop reads the most frames a second. Null,
    /// or a null return, is a loop that reads the settings in effect.
    uint32_t* (*max_frame_rate)(void* context){};

    /// Draws with the renderer and the hardware acceleration chosen from
    /// now on. Null is a game that asks the settings in effect each frame.
    void (*apply_render_tier)(
        void* context,
        oa::ui::engine_settings::Renderer renderer,
        oa::ui::engine_settings::HardwareAcceleration acceleration
    ){};

    /// Lays out what menu scaling or HUD scaling reaches again. Null lays
    /// out nothing.
    void (*apply_output_mode)(
        void* context,
        oa::ui::engine_settings::MenuScaling menu,
        bool hud_scaled,
        bool menu_moved,
        bool hud_moved
    ){};

    /// Shows or hides the frame statistics. Null has none.
    void (*show_frame_stats)(void* context, bool shown){};

    /// Tells whether the frame statistics show. Null is the settings' own
    /// value.
    bool (*frame_stats_shown)(void* context){};

    /// Writes the system's own record of the graphics card chosen for this
    /// program. Called only for the player's own profile. Null writes none.
    void (*write_graphics_card)(void* context, oa::ui::engine_settings::GraphicsCard card){};

    /// Keeps the game files in the device's backups, or out of them. Null
    /// is a platform that brings no game files in.
    void (*apply_game_files_backups)(void* context, bool backed_up){};
};

/// The servers. One lasts as long as the program's settings.
class SettingsServices {
  public:

    /// Makes the servers over a host.
    ///
    /// @param host what the program gives them; its `settings` is not null
    explicit SettingsServices(const SettingsHost& host);

    /// Puts back the renderer records of a retry that was never confirmed.
    ~SettingsServices();

    SettingsServices(const SettingsServices&) = delete;
    SettingsServices& operator=(const SettingsServices&) = delete;

    // -- The settings in effect ---------------------------------------------------

    /// Returns the settings in effect as the layer reads them
    /// (EngineServices::settings_in_effect), with left_click_orders as the
    /// game keeps it.
    ///
    /// @return the settings
    [[nodiscard]] const oa::ui::engine_settings::EngineSettings& in_effect();

    /// Returns the settings in effect after taking what changed outside the
    /// dialog (EngineServices::settings_taken_live).
    ///
    /// @return the settings
    [[nodiscard]] const oa::ui::engine_settings::EngineSettings& taken_live();

    /// Puts settings in effect: they become the settings in effect, and
    /// the one apply step takes what moved (apply_settings).
    ///
    /// @param chosen the settings
    /// @param step `changed`, or `kept` when they are stored next
    void apply(const oa::ui::engine_settings::EngineSettings& chosen, SettingsStep step);

    /// Writes settings to the preferences.
    ///
    /// @param opened what the file is taken to hold
    /// @param chosen the settings to store
    /// @param restored Restore defaults was pressed, so every key is written
    /// @return why they could not be saved; nothing when they were
    [[nodiscard]] std::optional<std::string> save(
        const oa::ui::engine_settings::EngineSettings& opened,
        const oa::ui::engine_settings::EngineSettings& chosen,
        bool restored
    );

    // -- The open dialog's session, one for each member of EngineServices -----------

    /// EngineServices::settings_opening. Starts the session's count of
    /// renderer retries afresh.
    ///
    /// @param[out] opening the facts
    void opening(SettingsOpening& opening);

    /// EngineServices::fill_settings.
    ///
    /// @param[in,out] dialog the dialog just made
    void fill(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::finish_filling_settings.
    ///
    /// @param[in,out] dialog the dialog, its registered pages in
    void finish_filling(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::refresh_settings.
    ///
    /// @param[in,out] dialog the open dialog
    /// @return true when it shows something else
    [[nodiscard]] bool refresh(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::end_settings_work.
    void end_work();

    /// EngineServices::take_renderer_retry.
    ///
    /// @param dialog the open dialog
    void take_renderer_retry(const oa::ui::engine_settings::Dialog& dialog);

    /// Writes the renderer records a retry cleared, as OK does.
    void keep_renderer_records();

    /// EngineServices::apply_changed_settings.
    ///
    /// @param[in,out] dialog the open dialog
    void apply_changed(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::apply_access_choices.
    ///
    /// @param chosen the dialog's choices
    void apply_access_choices(const oa::ui::engine_settings::EngineSettings& chosen);

    /// EngineServices::keep_settings.
    ///
    /// @param[in,out] dialog the open dialog
    /// @return what takes effect once the dialog has gone
    [[nodiscard]] KeptSettings keep(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::note_settings_left.
    ///
    /// @param page the section shown
    /// @param developer Developer Mode's list
    void note_left(
        oa::ui::engine_settings::Page page, const oa::ui::engine_settings::DeveloperList& developer
    );

    /// EngineServices::apply_screen_size.
    ///
    /// @param size the size OK moved to
    void apply_screen_size(oa::ui::engine_settings::ScreenSize size);

    /// EngineServices::report_failed_save.
    ///
    /// @param reason why the preferences were not written
    void report_failed_save(const std::string& reason);

    /// EngineServices::put_back_settings.
    ///
    /// @param[in,out] dialog the open dialog
    void put_back(oa::ui::engine_settings::Dialog& dialog);

    /// EngineServices::take_settings_request.
    ///
    /// @param[in,out] dialog the open dialog
    /// @param action the button
    void take_request(
        oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action
    );

    /// EngineServices::open_folder.
    ///
    /// @param folder the folder to show
    /// @return whether it was shown, and why not
    FolderOpening open_folder(const std::filesystem::path& folder);

    // -- The shared rows the program draws or stores ----------------------------------

    /// EngineServices::max_frame_rate_given.
    ///
    /// @return true while the command line holds the rate
    [[nodiscard]] bool max_frame_rate_given() const;

    /// EngineServices::set_max_frame_rate.
    ///
    /// @param frames_per_second the most frames a second
    void set_max_frame_rate(uint32_t frames_per_second);

    /// EngineServices::apply_render_tier.
    ///
    /// @param renderer the renderer chosen
    /// @param acceleration the hardware acceleration chosen
    void apply_render_tier(
        oa::ui::engine_settings::Renderer renderer,
        oa::ui::engine_settings::HardwareAcceleration acceleration
    );

    /// EngineServices::apply_output_mode.
    ///
    /// @param menu the menu scaling chosen
    /// @param hud_scaled HUD scaling is on
    /// @param menu_moved menu scaling moved
    /// @param hud_moved HUD scaling moved
    void apply_output_mode(
        oa::ui::engine_settings::MenuScaling menu, bool hud_scaled, bool menu_moved, bool hud_moved
    );

    /// EngineServices::show_frame_stats.
    ///
    /// @param shown the statistics show
    void show_frame_stats(bool shown);

    /// EngineServices::note_graphics_card_change.
    ///
    /// @param card the card chosen
    void note_graphics_card_change(oa::ui::engine_settings::GraphicsCard card);

    /// EngineServices::apply_game_files_backups.
    ///
    /// @param backed_up the game files are kept in the device's backups
    void apply_game_files_backups(bool backed_up);

  private:

    /// Returns the settings in effect, where the host keeps them.
    ///
    /// @return the settings
    [[nodiscard]] oa::ui::engine_settings::EngineSettings& current() const;

    /// Returns what Restore defaults puts back: the host's, or
    /// default_settings over its inputs.
    ///
    /// @return the defaults
    [[nodiscard]] oa::ui::engine_settings::EngineSettings defaults() const;

    /// Returns the preferences, or null when the host stores none.
    ///
    /// @return the preferences
    [[nodiscard]] oa::platform::preferences::Values* preferences() const;

    /// Puts back the renderer records a retry cleared, as Cancel does.
    void restore_renderer_records();

    /// Tells the screen reader the preference the preferences hold now, and
    /// draws the colours again.
    ///
    /// @param values the preferences
    void follow_access_preferences(const oa::platform::preferences::Values& values);

    SettingsHost host_; ///< what the program gives
    /// The settings in effect as in_effect() gives them, while that
    /// differs from them.
    oa::ui::engine_settings::EngineSettings shown_{};
    /// The open dialog's requests to try the graphics card afresh that the
    /// run has acted on.
    uint32_t retries_taken_{};
    /// The renderer host whose records the open dialog's retries cleared,
    /// which OK writes and Cancel puts back. Null when no retry cleared them.
    RendererHost* records_host_{};
    /// The open dialog's Screen size opened at the window's own size.
    bool window_screen_size_shown_{};
    /// The section the dialog showed when it last closed, for a host that
    /// keeps none.
    oa::ui::engine_settings::Page last_page_{oa::ui::engine_settings::Page::controls};
    /// Developer Mode's list when the dialog last closed, for a host that
    /// keeps none.
    std::optional<oa::ui::engine_settings::DeveloperList> last_developer_{};
    /// What OK last asked of the file-type switches, where a switch is the
    /// default opener; none before OK asked.
    std::optional<oa::platform::file_types::TypeSet> file_type_asked_{};
    /// The hint under File Type Registration, kept for this run.
    std::string file_type_kept_hint_{};
};

/// Fills the Settings members of an EngineServices, and the shared rows the
/// servers own, from the servers a context has. Every game binds them this
/// way; `Of` is the game's way from its context to its servers.
///
/// @tparam Of returns the servers of an EngineServices::context
/// @param[in,out] engine the record, its context already set
template <SettingsServices& (*Of)(void* context)>
void bind_settings_services(EngineServices& engine) {
    namespace settings = oa::ui::engine_settings;
    engine.settings_in_effect = [](void* context) { return &Of(context).in_effect(); };
    engine.settings_taken_live = [](void* context) { return &Of(context).taken_live(); };
    engine.settings_opening = [](void* context, SettingsOpening& opening) {
        Of(context).opening(opening);
    };
    engine.fill_settings = [](void* context, settings::Dialog& dialog) {
        Of(context).fill(dialog);
    };
    engine.finish_filling_settings = [](void* context, settings::Dialog& dialog) {
        Of(context).finish_filling(dialog);
    };
    engine.refresh_settings = [](void* context, settings::Dialog& dialog) {
        return Of(context).refresh(dialog);
    };
    engine.end_settings_work = [](void* context) { Of(context).end_work(); };
    engine.take_renderer_retry = [](void* context, settings::Dialog& dialog) {
        Of(context).take_renderer_retry(dialog);
    };
    engine.apply_changed_settings = [](void* context, settings::Dialog& dialog) {
        Of(context).apply_changed(dialog);
    };
    engine.apply_access_choices = [](void* context, const settings::EngineSettings& chosen) {
        Of(context).apply_access_choices(chosen);
    };
    engine.keep_settings = [](void* context, settings::Dialog& dialog) {
        return Of(context).keep(dialog);
    };
    engine.note_settings_left =
        [](void* context, settings::Page page, const settings::DeveloperList& developer) {
            Of(context).note_left(page, developer);
        };
    engine.apply_screen_size = [](void* context, settings::ScreenSize size) {
        Of(context).apply_screen_size(size);
    };
    engine.report_failed_save = [](void* context, const std::string& reason) {
        Of(context).report_failed_save(reason);
    };
    engine.put_back_settings = [](void* context, settings::Dialog& dialog) {
        Of(context).put_back(dialog);
    };
    engine.take_settings_request =
        [](void* context, settings::Dialog& dialog, settings::DialogAction action) {
            Of(context).take_request(dialog, action);
        };
    engine.open_folder = [](void* context, const std::filesystem::path& folder) {
        return Of(context).open_folder(folder);
    };
    // The six shared rows the servers own, as apply_settings calls them.
    engine.note_graphics_card_change = [](void* context, settings::GraphicsCard card) {
        Of(context).note_graphics_card_change(card);
    };
    engine.max_frame_rate_given = [](void* context) { return Of(context).max_frame_rate_given(); };
    engine.set_max_frame_rate = [](void* context, uint32_t frames_per_second) {
        Of(context).set_max_frame_rate(frames_per_second);
    };
    engine.show_frame_stats = [](void* context, bool shown) {
        Of(context).show_frame_stats(shown);
    };
    engine.apply_render_tier = [](void* context,
                                  settings::Renderer renderer,
                                  settings::HardwareAcceleration acceleration) {
        Of(context).apply_render_tier(renderer, acceleration);
    };
    engine.apply_output_mode = [](void* context,
                                  settings::MenuScaling menu,
                                  bool hud_scaled,
                                  bool menu_moved,
                                  bool hud_moved) {
        Of(context).apply_output_mode(menu, hud_scaled, menu_moved, hud_moved);
    };
    engine.apply_game_files_backups = [](void* context, bool backed_up) {
        Of(context).apply_game_files_backups(backed_up);
    };
}

} // namespace oa::app
