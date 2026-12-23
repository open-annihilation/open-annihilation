// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the OA layer needs from the engine: the window and its renderer, the
// touch controls, the keys the player's layout names, the preferences and
// the shared settings, and the parts of the interface that still live
// outside the layer. They are the same whichever game is running, so no game
// writes them: the code that owns the window and the settings fills this
// record. What only a game can know is GameSurface (game_surface.hpp).
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/shell/canvas_placement.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_editor/overlay.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/library/library.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {
struct MutatorListHold;
struct BrainListHold;
} // namespace oa::ui::oa_layer

namespace oa::app {

/// The gamma correction of what is presented.
struct PresentGamma {
    /// The output level of each input level; empty presents every level as it is.
    std::span<const uint8_t> levels{};
    /// No level changes, so nothing need be corrected.
    bool identity{true};
};

/// One chip of the latches and sticky modifiers that are on.
struct LatchChip {
    std::string text{}; ///< the words
    bool filled{};      ///< filled when latched or locked; outlined when only armed
};

/// What the engine knows when Settings opens.
struct SettingsOpening {
    /// What Restore defaults puts back.
    oa::ui::engine_settings::EngineSettings defaults{};
    /// What holds a row as it is. The layer adds the game's part: a match, a
    /// shared game, a replay and Enhanced Mode.
    oa::ui::engine_settings::GameState state{};
    std::string version{}; ///< this build's version, as the dialog's header shows it
    oa::ui::engine_settings::AccelerationStatus acceleration{}; ///< the renderer's status
    /// The system's language; null when no pack and no word of it is known.
    const oa::data::languages::Language* system_language{};
    bool touch{};      ///< the touch controls are on
    bool controller{}; ///< a gamepad has sent input
    /// This platform brings game files in, so the main menu's dialog lists
    /// Game files.
    bool game_files{};
    /// The section Settings was last left at.
    oa::ui::engine_settings::Page page{};
    /// Developer Mode's list as it was last left; none when it was not shown.
    std::optional<oa::ui::engine_settings::DeveloperList> developer{};
};

/// The options of the mod being played, as its options dialog opens.
struct ModOptionsFacts {
    oa::ui::engine_settings::ModOptions current{};  ///< the options in effect
    oa::ui::engine_settings::ModOptions defaults{}; ///< what Restore defaults puts back
    oa::ui::engine_settings::Locks locks{};         ///< the rows the mod does not let change
    std::string version{}; ///< this build's version, as the dialog's header shows it
};

/// What OK kept, which takes effect once the dialog has gone.
struct KeptSettings {
    /// The screen size to apply now; none when it did not move.
    std::optional<oa::ui::engine_settings::ScreenSize> screen_size{};
    /// The registered pages' keys OK changed, whose owners are told once saved.
    std::vector<oa::ui::engine_settings::RegisteredWrite> registered{};
    /// Why the settings could not be saved; none when they were.
    std::optional<std::string> failure{};
};

/// What the engine provides to the OA layer. The layer keeps a copy. A null
/// member is handled as that member's comment says, so that a test can give
/// only what it looks at; the program fills every one.
///
/// Every function is called on the thread that runs the game's frames, while
/// the layer exists, and takes `context` back first.
struct EngineServices {
    void* context{}; ///< passed back to every member

    // -- The window and the frame -------------------------------------------

    /// Returns the window. Null, or a null return, places the front end's
    /// screens on the picture alone, at one pixel a point.
    SDL_Window* (*window)(void* context){};

    /// Returns the renderer that presents the window. Null, or a null
    /// return, composes the screens into the game's frame instead of
    /// presenting them over it, and draws no badge and no focus ring.
    SDL_Renderer* (*renderer)(void* context){};

    /// Returns the largest texture side the renderer takes, in pixels. Null
    /// is 0, which uploads at the drawing's own size.
    uint32_t (*texture_limit)(void* context){};

    /// Returns the scale mode a picture copied pixel for pixel is drawn
    /// with. Null is SDL_SCALEMODE_NEAREST.
    SDL_ScaleMode (*one_to_one_scale_mode)(void* context){};

    /// Returns the gamma correction in effect. Null is identity.
    PresentGamma (*gamma)(void* context){};

    /// Corrects pixels by that gamma, in place. Null leaves them as they
    /// are; it is called only while gamma is not identity.
    void (*apply_gamma)(void* context, uint8_t* rgb, std::size_t pixels, std::size_t stride){};

    /// Returns how the front end's picture is fitted to the window. Null is
    /// MenuScaling's default.
    oa::ui::engine_settings::MenuScaling (*menu_scaling)(void* context){};

    /// Tells whether the frame being produced is drawn without the cursor,
    /// for a picture of it, so the screens are composed into it. Null is
    /// false.
    bool (*frame_without_cursor)(void* context){};

    /// Gives where the canvas lies in the window, which the focus ring is
    /// placed by, returning false when there is no window. Null is false.
    bool (*window_placement)(void* context, automation::WindowPlacement& placement){};

    // -- Pointers, touch and text ---------------------------------------------

    /// Tells whether the touch controls are on, which places the screens in
    /// the window's safe area. Null is false.
    bool (*touch_controls_active)(void* context){};

    /// Tells whether the window is phone class, where the match's screens
    /// fit the safe area while the touch controls are on. Null is false.
    bool (*touch_phone_class)(void* context){};

    /// Tells whether the last pointer was a finger, which presses the nearest
    /// control within reach and holds a window's title before it moves.
    /// Null is false: every pointer is a mouse.
    bool (*finger_pointer)(void* context){};

    /// Returns a finger's reach, in pixels of what is drawn at a scale.
    /// Called only while finger_pointer is true; null is 1.
    int32_t (*finger_reach)(void* context, double canvas_per_pixel){};

    /// Returns where the pointer is, in the coordinates input arrives in,
    /// for the focus ring that hides when the pointer moves. Null is 0, 0.
    oa::ui::display_layout::Point (*pointer)(void* context){};

    /// Starts the window's text input for a field, in the coordinates input
    /// arrives in. Null starts none: a field takes no typed text.
    void (*start_text_input)(void* context, oa::ui::display_layout::Rect field){};

    /// Stops the text input start_text_input started. Null does nothing.
    void (*stop_text_input)(void* context){};

    // -- The keys the player's layout names -----------------------------------

    /// Returns the action the player's layout gives a key on a screen of the
    /// layer ("ui.screen-cancel"), or empty. Null is empty: only the kit's
    /// own keys and Escape reach the screens.
    std::string (*screen_action_for_key)(void* context, uint32_t sdl_key, uint16_t modifiers){};

    /// Returns the actions this frame's key fired. Null gives none.
    std::span<const oa::ui::key_bindings::ActionEvent> (*action_events)(void* context){};

    /// Lists the latches and sticky modifiers that are on, in the order they
    /// were turned on, clearing the list first. Null lists none.
    void (*latch_chips)(void* context, std::vector<LatchChip>& chips){};

    /// Fills the keys overlay's inputs as the match lays the overlay out.
    /// Null leaves them empty: Arrange overlays' sample shows no keys.
    void (*fill_keys_overlay)(void* context, oa::ui::key_editor::OverlayInputs& inputs){};

    /// Returns where the keys overlay would lay itself out over the match
    /// now, open or not, in canvas pixels. Null is empty: the overlay has no
    /// place of its own to move from.
    oa::ui::display_layout::Rect (*keys_overlay_place)(void* context){};

    // -- The preferences and the settings in effect -----------------------------

    /// Returns the player's preferences, which keep the windows' and the
    /// overlays' places, the Window size and Always show focus. Null, or a
    /// null return, keeps nothing: every window shows unmoved.
    std::map<std::string, std::string>* (*preferences)(void* context){};

    /// Writes the preferences after the layer changed them. Null writes
    /// nothing.
    void (*write_preferences)(void* context){};

    /// Returns the settings in effect, with the open dialog's choices as they
    /// are chosen. Their `left_click_orders` is the orders scheme the player
    /// plays with, which a game that keeps it elsewhere fills in. Null is the
    /// defaults.
    const oa::ui::engine_settings::EngineSettings* (*settings_in_effect)(void* context){};

    /// Returns the settings in effect after taking what changed outside the
    /// dialog (the window's size, a key). Null is settings_in_effect.
    const oa::ui::engine_settings::EngineSettings* (*settings_taken_live)(void* context){};

    // -- The open settings dialog, which is the layer's ---------------------------
    //
    // The settings in effect above and the members of this section are served
    // for every game by the settings' servers (settings_services.hpp), which
    // bind_settings_services fills them from.

    /// Fills what the engine knows before the dialog is made. Null leaves
    /// SettingsOpening's defaults.
    void (*settings_opening)(void* context, SettingsOpening& opening){};

    /// Fills the rows the engine keeps beside its settings, once the dialog
    /// is made: the display's sizes, the gamepad, the downloads, the managed
    /// game files, the updates, the languages. It starts the check of those
    /// files. Null leaves them empty.
    void (*fill_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Finishes the open dialog once its registered pages are in: the file
    /// types this copy opens, and the key layout. Null leaves them as made.
    void (*finish_filling_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Brings the open dialog up to date with what changes outside its input
    /// (the renderer's status, the graphics cards, the touch controls, a
    /// gamepad, the language downloads, the updates, the check and the copy
    /// of the game files), returning true when it shows something else. Null
    /// changes nothing.
    bool (*refresh_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Ends the work the open dialog started, such as a check or a copy of
    /// the game files, waiting for it. Called first at OK and at Cancel, for
    /// the options of a mod too. Null has none to end.
    void (*end_settings_work)(void* context){};

    /// Takes the dialog's request to try a renderer again, before a change or
    /// OK is applied. Null does nothing.
    void (*take_renderer_retry)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Puts a change of the open dialog in effect, but for what waits for OK.
    /// Null does nothing.
    void (*apply_changed_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Puts the dialog's colour vision and screen reader choices in effect,
    /// once the screens are laid out for the change. Null does nothing.
    void (*apply_access_choices)(
        void* context, const oa::ui::engine_settings::EngineSettings& chosen
    ){};

    /// Puts what OK kept in effect and saves it. Null keeps nothing and
    /// reports no failure.
    KeptSettings (*keep_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Remembers where Settings was left, for the next SettingsOpening, as
    /// OK or Cancel closes the dialog. Null forgets it.
    void (*note_settings_left)(
        void* context,
        oa::ui::engine_settings::Page page,
        const oa::ui::engine_settings::DeveloperList& developer
    ){};

    /// Applies a screen size OK moved to, once the dialog has gone. Null does
    /// nothing.
    void (*apply_screen_size)(void* context, oa::ui::engine_settings::ScreenSize size){};

    /// Tells the player why the settings were not saved. Null tells nothing.
    void (*report_failed_save)(void* context, const std::string& reason){};

    /// Cancel: puts the settings the dialog opened with back. Null does
    /// nothing.
    void (*put_back_settings)(void* context, oa::ui::engine_settings::Dialog& dialog){};

    /// Takes a button of the dialog whose work is the engine's: the game
    /// files screen, the check and the copy of the game files, the key
    /// editor, the downloads, the updates, the languages and the registries.
    /// The dialog stays open. Null does nothing.
    void (*take_settings_request)(
        void* context,
        oa::ui::engine_settings::Dialog& dialog,
        oa::ui::engine_settings::DialogAction action
    ){};

    /// Shows a folder in the system's file manager, making it first when it
    /// is not there, and returns why it could not, which the dialog shows.
    /// Null opens none and gives no reason.
    FolderOpening (*open_folder)(void* context, const std::filesystem::path& folder){};

    // -- Putting the shared rows of Settings in effect -----------------------------
    //
    // apply_settings (settings_sink.hpp) calls these, in this order, for
    // whichever game is running. One that says "moved" is called only when
    // its row differs from the settings that were in effect; the others are
    // called for every change. A null member is a row that does nothing. The
    // settings' servers own six of them for every game: the graphics card,
    // the maximum frame rate, the frame statistics, the renderer and hardware
    // acceleration, menu and HUD scaling, and the device backups.

    /// Tells the battle camera the settings: the zoom and its limits, the
    /// view past the map's edge, the pans and the drags' directions.
    void (*apply_battle_camera)(
        void* context, const oa::ui::engine_settings::EngineSettings& chosen
    ){};

    /// Puts Full 3D and the unlocked camera in effect, when either moved.
    void (*apply_live_camera)(void* context, bool full_3d_allowed, bool unlocked){};

    /// Turns sticky modifiers on or off, when the row moved.
    void (*apply_sticky_modifiers)(void* context, bool on){};

    /// Turns the pointer keys on or off, when the row moved.
    void (*apply_pointer_keys)(void* context, bool on){};

    /// Drops a hold that has not finished, when Hold to confirm went off.
    void (*cancel_hold_confirm)(void* context){};

    /// Drops a press that waits for the order wheel and closes a wheel the
    /// mouse opened, when the row moved.
    void (*cancel_order_wheel)(void* context){};

    /// Notes the graphics card chosen, which applies from the next start,
    /// when the row moved.
    void (*note_graphics_card_change)(void* context, oa::ui::engine_settings::GraphicsCard card){};

    /// Tells whether the command line gave this run's maximum frame rate,
    /// which then holds whatever the setting is. Asked at every change.
    /// Null is false.
    bool (*max_frame_rate_given)(void* context){};

    /// Sets the most frames a second. Not called while max_frame_rate_given
    /// is true.
    void (*set_max_frame_rate)(void* context, uint32_t frames_per_second){};

    /// Sets how finely units are drawn: enhanced anti-aliasing's factor, 1
    /// for off.
    void (*set_unit_supersampling)(void* context, uint32_t factor){};

    /// Shows or hides the frame statistics, when the row moved.
    void (*show_frame_stats)(void* context, bool shown){};

    /// Sets the span of the performance graph, in seconds. Another span
    /// starts the graph afresh.
    void (*set_frame_graph_seconds)(void* context, uint32_t seconds){};

    /// Puts the renderer and hardware acceleration in effect, when either
    /// moved.
    void (*apply_render_tier)(
        void* context,
        oa::ui::engine_settings::Renderer renderer,
        oa::ui::engine_settings::HardwareAcceleration acceleration
    ){};

    /// Puts vertical sync in effect as the settings and the renderer allow.
    void (*apply_vertical_sync)(void* context){};

    /// Puts menu scaling and HUD scaling in effect, when either moved.
    /// `menu_moved` and `hud_moved` say which, so that the server lays out
    /// only what the moved row reaches.
    void (*apply_output_mode)(
        void* context,
        oa::ui::engine_settings::MenuScaling menu,
        bool hud_scaled,
        bool menu_moved,
        bool hud_moved
    ){};

    /// Resolves the rules played again, when Enhanced Mode, Developer Mode
    /// or a hack's override moved. It throws std::exception when the rules
    /// cannot be played with the choice, and apply_settings lets that
    /// through. Null is a game without profile layers.
    void (*apply_hack_overrides)(void* context){};

    /// Shows the language chosen, "system" or a tag.
    void (*set_language_choice)(void* context, std::string_view choice){};

    /// Includes the game files in the device's backups or leaves them out,
    /// when the row moved.
    void (*apply_game_files_backups)(void* context, bool backed_up){};

    /// Leaves the graphics packs named out of the picture and draws with
    /// every other one, from the next frame. `off` holds the ids of the packs
    /// that are off (EngineSettings::graphics_packs_off), and
    /// `shader_packages` says whether the player's shader packages are read
    /// (EngineSettings::shader_packages). Called for every change, since the
    /// game that ran before this one may have left its own choice in effect.
    void (*apply_graphics_packs)(
        void* context, std::span<const std::string> off, bool shader_packages
    ){};

    /// Puts the key timings of the settings in effect.
    void (*apply_key_timings)(void* context){};

    // -- The options of the mod being played ------------------------------------------

    /// Tells whether the mod being played offers a dialog of its options,
    /// which the options key then opens. Null is false.
    bool (*mod_options_offered)(void* context){};

    /// Fills the options of the mod being played from its profile, as their
    /// dialog opens. What an option changes in play is the game's
    /// (GameSurface::apply_mod_options). Called only while
    /// mod_options_offered is true; null leaves ModOptionsFacts' defaults.
    void (*mod_options)(void* context, ModOptionsFacts& facts){};

    // -- The interface's fonts --------------------------------------------------------

    /// Adds the faces the language shown needs to the interface's fonts,
    /// telling whether they changed since `generation`. Null adds none.
    bool (*follow_language_fonts)(
        void* context,
        oa::platform::text_font::FontStack* stack,
        std::optional<uint64_t>& generation
    ){};

    /// Notes how long a phase of the layer's own took, from `began_ms` on
    /// oa::platform::tick_ms's clock. Null notes nothing.
    void (*note_timing)(void* context, std::string_view phase, uint32_t began_ms){};

    // -- The Library and the game switch -------------------------------------------------

    /// The Library's host (`oa::ui::oa_layer::LibraryHost`). The four members
    /// below are called with this, not with `context`. Null is no Library,
    /// and each member then does what a null function does.
    void* library_host{};

    /// Opens the Library, at a tab or on Games. Called with `library_host`.
    /// A null function, or a null host, opens nothing.
    void (*open_library)(void* context, std::optional<oa::ui::library::Tab> tab){};

    /// Returns what the OA button wears: the count of added packages, a dot
    /// while updates wait, or a spinner. Called with `library_host`. A null
    /// function, or a null host, wears nothing.
    oa::ui::kit::OaButtonMark (*library_mark)(void* context){};

    /// Returns how many updates of the player's packages wait. Called with
    /// `library_host`. A null function, or a null host, is 0.
    std::size_t (*library_update_count)(void* context){};

    /// Returns the words of the button that switches the game. Called with
    /// `library_host`. A null function, or a null host, is empty, and the
    /// button is not listed for automation.
    std::string (*game_switch_text)(void* context){};

    /// Returns the short name of the other game, which is drawn on that
    /// button. Null draws the button without words.
    std::string_view (*game_switch_label)(void* context){};

    // -- Automation -------------------------------------------------------------------------

    /// Returns the words of the badge that shows while an automation client
    /// is connected, empty while none is. `match_running` and `clock_held`
    /// are the game's (GameSurface). Null shows no badge.
    std::string_view (*connection_badge)(void* context, bool match_running, bool clock_held){};

    // -- The interface's screens over a room -------------------------------------------------

    /// Forgets what the last tick read from a room, before the layer lays
    /// its screens out. Null does nothing.
    void (*forget_room_reads)(void* context){};

    /// Opens, keeps or closes the interface's screens over the game's setup
    /// screens: the presence card, More maps, the Mutators button and the
    /// seats' brains. Called each tick once the screens are laid out. Null
    /// does nothing.
    void (*keep_setup_screens)(void* context){};

    /// Opens, keeps or closes the interface's screens over a network room:
    /// its brains, the question about results that differ, its chat's
    /// mutators and Get map. Called each tick after the game's own screens
    /// are kept. Null does nothing.
    void (*keep_room_screens)(void* context){};

    // -- The mutator picker and the brain picker ----------------------------------------------

    /// Where the mutator picker reads what it lists and queues a download.
    /// The record is the engine's, which may put another feed in it while
    /// the layer exists. Null opens no mutator picker.
    const MutatorPickerFeed* mutator_picker_feed{};

    /// Where the brain picker reads the brains it lists. The record is the
    /// engine's, as the mutator feed is. Null opens no brain picker.
    const BrainPickerFeed* brain_picker_feed{};

    /// Returns the download queue, each item as it stands now, which the
    /// mutator picker follows the downloads it queued by. Null is an empty
    /// queue: a queued mutator shows as waiting until a list brings it.
    std::vector<content::DownloadView> (*downloads)(void* context){};

    /// Returns what the mutator picker and the engine's list builder share
    /// while the picker is open (oa/ui/oa_layer/picker_lists.hpp), making it
    /// when there is none. The picker empties it as it closes. Null, or a
    /// null return, has the picker keep one of its own, which no list
    /// builder reads.
    oa::ui::oa_layer::MutatorListHold* (*mutator_list_hold)(void* context){};

    /// Returns the pictures the engine's list builder keeps for the brain
    /// picker's rows, which the picker empties as it closes. Null, or a null
    /// return, has none to empty.
    oa::ui::oa_layer::BrainListHold* (*brain_list_hold)(void* context){};
};

} // namespace oa::app
