// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the OA layer needs from the game it shows over: facts only that game
// can know. Where the player is, where the game's own menus leave room for
// the OA buttons, how its match lies in the window, and the rows of Settings
// that are its own. A game fills one GameSurface; the layer keeps a copy and
// reaches the game only through it.
//
// What the engine itself owns (the window, the renderer, the preferences,
// the settings in effect, the key layouts) is EngineServices
// (engine_services.hpp), which no game writes.
// docs/development/game-surface.md says what a new game writes.
#pragma once

#include "oa/app/shell/automation_control.hpp"
#include "oa/data/brain_library/seats.hpp"
#include "oa/data/mod_profile/overrides.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/facts.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/mutator_picker/model.hpp"
#include "oa/ui/screen_registry.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// Where the player is, as the OA layer tells its screens apart.
enum class GamePlace : uint8_t {
    front_end, ///< a screen of the game's front end other than its main menu
    main_menu, ///< the game's main menu
    match      ///< the match's screen, played or paused
};

/// The size of the front end's picture, in its own pixels.
struct FrontPictureSize {
    int32_t width{};  ///< across
    int32_t height{}; ///< down
};

/// Where the OA buttons of the game's main menu are, in the front end's
/// picture's pixels. An empty rectangle is a button that does not show.
struct FrontButtonPlaces {
    oa::ui::kit::Rect library{};  ///< the OA button, which opens the Library
    oa::ui::kit::Rect settings{}; ///< the Settings button beside it
};

/// An OA badge beside a player of a network room, in the front end's
/// picture's pixels. The player's copy runs Open Annihilation.
struct PresenceBadge {
    oa::ui::kit::Rect icon{}; ///< the OA icon
    /// The square of the dot that tells the player's rules differ from this
    /// copy's. Empty when they agree.
    oa::ui::kit::Rect rules_dot{};
};

/// What the OA Settings button of the in-match menu says and whether it is held.
struct MatchButtonLook {
    std::string_view caption{}; ///< its words, in the language shown
    bool pressed{};             ///< it is held down
};

/// The OA Settings button as a game draws it in its in-match menu's look.
struct MatchButtonFace {
    uint32_t width{};            ///< columns
    uint32_t height{};           ///< rows
    std::vector<uint8_t> rgba{}; ///< red, green, blue and alpha; clear where no part of it is drawn
};

/// How the game writes words on the battlefield, which the chat line's place
/// is worked out from.
struct BattlefieldText {
    int32_t scale{1};        ///< whole pixels to one of its points
    int32_t line_height{12}; ///< a line, in its points
};

/// What the game knows when Settings opens. A field the game does not set
/// keeps its default, which is the base game outside a match.
struct SettingsFacts {
    /// The players the skirmish setup has. 0 while the setup is not loaded:
    /// the dialog then shows the settings' own count.
    int32_t skirmish_players{};
    /// The highest unit limit the dialog offers.
    uint16_t highest_unit_limit{oa::ui::engine_settings::highest_unit_limit};
    /// The base id of the game whose standard hacks Developer lists.
    std::string_view hacks_game{oa::data::mod_profile::base_game_id};
    /// The state the mod played gives each of them, before the player's own
    /// changes; empty for none of them on.
    std::vector<oa::data::mod_profile::HackState> profile_hacks{};
    bool shared_match{}; ///< the match is shared with other machines
    bool replay{};       ///< the match is a replay
    /// What holds Enhanced Mode as it is.
    oa::ui::engine_settings::Lock enhanced_mode_lock{};
    /// The game draws the lights, the heat, the flashes and the far units' rows
    /// in Full 3D alone, so their rows are locked in the other renderers.
    bool card_draws_effects{};
    /// Enhanced Mode in the match being played. None outside a match.
    std::optional<bool> match_enhanced_mode{};
    /// The limits the mod played fixes.
    oa::ui::engine_settings::ModLimitsShown mod_limits{};
    /// Controls and Sound show the rows of a game that keeps its volumes,
    /// spoken replies and pointer among its own options.
    bool game_controls{};
    /// The renderers the game draws with, in the order Graphics lists them.
    /// Empty offers every renderer.
    std::vector<oa::ui::engine_settings::Renderer> offered_renderers{};
    /// The rows that do nothing in this game, which Settings leaves out. They
    /// outlive the dialog.
    std::span<const oa::ui::engine_settings::Setting> left_out{};
};

/// Where an open settings dialog stands when the layer tells the game.
enum class SettingsStep : uint8_t {
    opened,  ///< the dialog is about to open: keep what Cancel has to put back
    changed, ///< a choice moved: put it in effect while the dialog stays open
    closing, ///< OK or Cancel was pressed, and nothing has changed yet
    kept,    ///< OK: put it in effect and store it
    put_back ///< Cancel: put back what `opened` kept
};

/// A game's own keys: the table it plays with, and the keys its menus show.
struct GameKeys {
    /// The game's own key table, as a layout under the player's. An empty
    /// one is a game whose keys are the engine's defaults.
    oa::ui::key_bindings::Layout table{};
    /// The quick keys its menus and panels show, and its unit categories.
    oa::ui::key_bindings::ModData menus{};
};

/// One computer player of the setup a game shows.
struct SetupSeat {
    int32_t slot{};     ///< the game's number of the seat
    std::string name{}; ///< the seat, as the player reads it
    /// Where its brain button stands, in the front end's picture's pixels.
    /// Without a positive width and height the layer draws none: the game
    /// draws its own, or the seat has none.
    oa::ui::kit::Rect button{};
    oa::ui::brain_picker::Choice choice{}; ///< who plays it now
};

/// One mutator the Mutators card names.
struct MutatorsCardItem {
    std::string name{}; ///< its name, or its id
    bool lacking{};     ///< this machine does not have the host's release

    /// Compares what two rows show.
    friend bool operator==(const MutatorsCardItem&, const MutatorsCardItem&) = default;
};

/// One action, download bar or message in the setup's picture.
struct SetupOffer {
    oa::ui::kit::Rect place{};
    std::string control{};
    std::string caption{};
    bool button{};
    std::optional<int32_t> progress{}; ///< thousandths
    std::string name{}; ///< the package's name in the caption, which is shortened first
};

/// The setup a game shows before a match: a skirmish, a network room or a
/// campaign, where the player chooses mutators and who plays each computer
/// player.
struct SetupShown {
    oa::ui::mutator_picker::Setup kind{}; ///< skirmish, network room or campaign
    bool host{true};                      ///< false for a guest, who can only look
    /// Where the Mutators button stands, in the front end's picture's
    /// pixels. Without a positive width and height the layer draws none.
    oa::ui::kit::Rect mutators_button{};
    /// Optional shortcut to the Library's Maps tab, in the same pixels.
    oa::ui::kit::Rect maps_button{};
    /// The game draws the Mutators button and the seats' brain buttons itself, in its own
    /// screen's look. The layer still takes their presses.
    bool buttons_drawn{};
    std::vector<SetupSeat> seats{}; ///< its computer players
    /// The setup's difficulty, which a new brain's level starts at.
    oa::data::brain_library::Difficulty difficulty{};
    bool level_fixed{}; ///< the game's Difficulty control sets every built-in player's level
    /// The built-in player's three levels as the game names them, easy then
    /// medium then hard, in the language shown. All empty when that player
    /// has no levels.
    std::array<std::string, 3> level_names{};
    /// The button the game's keys rest on, without the layer's prefix.
    std::string focused_button{};
    /// The active set, in play order, for the Mutators button's card.
    std::vector<MutatorsCardItem> card_items{};
    /// The room's waiting line while a guest lacks a mutator.
    std::string waiting{};
    std::vector<SetupOffer> offers{}; ///< room downloads and readiness
};

/// What the layer asks a game to play. The sound files are the game's.
enum class LayerSound : uint8_t {
    open,   ///< a screen of the layer opens
    accept, ///< OK closes it
    cancel, ///< Cancel, Close, the X or Escape closes it
    press   ///< a page, a tab, a switch, a drop-down or a button inside it is pressed
};

/// What a game provides so the OA layer can show over it. The layer keeps a
/// copy. A null member is handled as that member's comment says; a game
/// leaves null only what it does not have.
///
/// Every function is called on the thread that runs the game's frames, while
/// the layer exists, and takes `context` back first.
struct GameSurface {
    void* context{}; ///< passed back to every member

    /// The colours OA's own screens and buttons are drawn in; never null.
    const oa::ui::kit::Tones* tones{&oa::ui::kit::grey_tones};

    // -- Where the player is ----------------------------------------------

    /// Tells where the player is. Null is the front end: no screen of the
    /// layer that belongs to the main menu or a match shows.
    GamePlace (*place)(void* context){};

    /// Returns the game's own id of the screen it shows. A notice or a
    /// question keeps the id of the screen it was opened over and shows only
    /// there. Null is 0.
    ScreenId (*screen)(void* context){};

    /// Returns the name the automation tree gives the screen shown. Null is
    /// empty, which the focus ring takes as one place for every screen.
    std::string (*screen_name)(void* context){};

    /// Names the page of the game's in-match panel that shows, which a quick
    /// key may turn, so that the focus ring hides when it does. Null is
    /// empty: the panel has one page.
    std::string (*match_panel_page)(void* context){};

    /// Tells whether a match is loaded. Null is false: no overlay of the
    /// battlefield is placed, and Settings does not open in a match.
    bool (*match_loaded)(void* context){};

    /// Tells whether the loaded match has ended, so that Settings no longer
    /// opens over it. Null is false.
    bool (*match_finished)(void* context){};

    /// Tells whether a match is being played, for the badge of an
    /// automation client's connection. Null is false.
    bool (*match_running)(void* context){};

    /// Tells whether the match's clock holds for an automation client that
    /// steps it. Null is false.
    bool (*clock_held)(void* context){};

    /// Tells whether the game's own in-match menu shows with room beside it
    /// for Settings. Settings opened in a match closes as OK once it no
    /// longer does. Null is false: Settings does not stay open in a match.
    bool (*game_menu_shown)(void* context){};

    /// Tells whether one of the game's own message boxes shows, which holds
    /// back a waiting notice or question. Null is false.
    bool (*game_modal_shown)(void* context){};

    /// Pauses the match and shows the game's own in-match menu, as the
    /// player's own key does, returning whether it shows now with room for
    /// Settings (game_menu_shown). False while a panel or a message box of
    /// the game is in the way. Null is false: Settings opens in a match only
    /// from that menu.
    bool (*pause)(void* context){};

    // -- The front end ------------------------------------------------------

    /// Returns the size of the front end's picture, which is also the canvas
    /// without a renderer. Null is 0 by 0: no front end screen shows.
    FrontPictureSize (*front_picture_size)(void* context){};

    /// Tells whether the OA buttons show on the game's main menu. Null is
    /// false: none shows there, and none is listed for automation.
    bool (*front_buttons_shown)(void* context){};

    /// Returns where the game's main menu leaves room for the OA buttons.
    /// Null is every button empty.
    FrontButtonPlaces (*front_button_places)(void* context){};

    /// Lists the OA badges of the players the front end's screen shows,
    /// clearing the list first. The game draws its own in the picture; the
    /// layer draws each again over it, at the window's resolution. Null
    /// lists none.
    void (*presence_badges)(void* context, std::vector<PresenceBadge>& badges){};

    // -- The match ----------------------------------------------------------

    /// Returns the match's layout on the window's canvas, which the layer
    /// places its screens and the OA button by in a match. Called only while
    /// place is match; null, or a null return, shows no screen in a match.
    const oa::ui::display_layout::MatchLayout* (*match_layout)(void* context){};

    /// Gives the layout a match would have in the window now, for Arrange
    /// overlays opened from the front end, returning false when the window
    /// has none. Null is false: Arrange overlays shows only in a match.
    bool (*next_match_layout)(void* context, oa::ui::display_layout::MatchLayout& layout){};

    /// Returns the battlefield's part of the window where the overlays (the
    /// keys overlay, the chat line, the latch chips) lie. Null is empty:
    /// none is placed.
    oa::ui::display_layout::Rect (*overlay_area)(void* context){};

    /// Returns how the game writes words on the battlefield. Null is
    /// BattlefieldText's defaults.
    BattlefieldText (*battlefield_text)(void* context){};

    /// Returns where the OA Settings button stands in the game's in-match
    /// menu, in window pixels, fitted to the safe area when `fit_safe_area`
    /// is true. Called only while game_menu_shown is true. Null, or an empty
    /// rectangle, is a menu without room for one: the layer shows, lists and
    /// takes none there.
    oa::ui::display_layout::Rect (*match_button_place)(void* context, bool fit_safe_area){};

    /// Draws the OA Settings button in the look of the in-match menu it
    /// stands in, at the menu's own size; the layer fits it to
    /// match_button_place and darkens it with the menu. Null draws the UI
    /// kit's button, and at a square place the Settings icon alone.
    MatchButtonFace (*match_button_face)(void* context, const MatchButtonLook& look){};

    // -- Settings -------------------------------------------------------------

    /// Fills what the game knows when Settings opens. Null leaves every field
    /// as it is.
    void (*settings_facts)(void* context, SettingsFacts& facts){};

    /// Returns the folder a button of Your files opens, which the engine
    /// makes when it is not there. Null, or an empty path, opens none.
    std::filesystem::path (*player_folder)(
        void* context, oa::ui::engine_settings::FolderButton button
    ){};

    /// Takes the rows of Settings only this game has, once the engine has
    /// taken the shared ones. Called at `opened` before the dialog is made,
    /// with the settings in effect as both; at `changed` once, after the
    /// shared rows of the same change, also for a change made outside the
    /// dialog; at `closing` before anything of OK or Cancel is done; at
    /// `kept` once, after the shared rows and before the save, so that what
    /// the game writes into the preferences goes out in the same flush; and
    /// at `put_back` once the engine has put the shared rows back. `before`
    /// and `chosen` say what moved: at `changed` and `kept`, `before` is the
    /// settings that were in effect. The options of a mod are
    /// apply_mod_options' instead. Null is a game without rows of its own.
    void (*apply_game_rows)(
        void* context,
        const oa::ui::engine_settings::EngineSettings& before,
        const oa::ui::engine_settings::EngineSettings& chosen,
        SettingsStep step
    ){};

    /// Puts the options of the mod being played in effect, at `changed`,
    /// `kept` and `put_back`. It stores them at `kept`; at `put_back` they
    /// are the options the dialog opened with. Null does nothing.
    void (*apply_mod_options)(
        void* context, const oa::ui::engine_settings::ModOptions& options, SettingsStep step
    ){};

    /// Returns the game's own pages of Settings, which follow the pages the
    /// screens registered. Called when the dialog is made. The game keeps the
    /// rows until the dialog has gone. Null is a game without pages.
    std::span<const oa::ui::engine_settings::RegisteredPage> (*registered_pages)(void* context){};

    // -- The game's look and sound ----------------------------------------------

    /// Loads the game's own fonts for the Classic look, once. False means
    /// their files are missing or damaged, and no screen of the layer shows.
    /// Null is a game without such fonts: every look writes in the
    /// interface's own.
    bool (*classic_fonts)(void* context, oa::ui::kit::Fonts& fonts){};
    /// Where classic_fonts fails, every look writes in the interface's own
    /// fonts, as a game without fonts of its own does, and every screen shows.
    bool classic_fonts_optional{};

    /// Plays the game's own sound for what a screen of the layer did. Null
    /// plays none.
    void (*play_sound)(void* context, LayerSound sound){};

    // -- The Library ----------------------------------------------------------------

    /// Fills what the Library reads from this game. Null leaves the facts
    /// empty: the base is unnamed, and the switch words are Total
    /// Annihilation's.
    void (*library_facts)(void* context, LibraryFacts& facts){};

    /// A count that moves when library_facts would fill something else.
    /// Null never moves.
    uint64_t (*library_facts_generation)(void* context){};

    /// Tells whether the Library may open and stay over a screen of the front
    /// end other than the main menu, such as the one a game opens its
    /// recordings from. Null is false: it opens on the main menu, and on Games
    /// over a paused match.
    bool (*library_allowed_here)(void* context){};

    // -- The game's keys ------------------------------------------------------------

    /// Fills the game's own keys. The table is a step of key resolution,
    /// after the engine's defaults and before the layout the player chose.
    /// Null is a game with no table and no keys in its menus.
    void (*own_keys)(void* context, GameKeys& keys){};

    /// A count that moves when own_keys would fill something else. Null
    /// never moves.
    uint64_t (*own_keys_generation)(void* context){};

    /// Tells what the game does with an action of the registry under the
    /// pointer scheme the player uses. The keys it plays by, the key editor
    /// and the keys overlay are all resolved with it, so they name the same
    /// actions: one the game does not have is in none of them, and one whose
    /// keys the game reads itself cannot be moved. Null is a game that answers
    /// every action by its bindings.
    oa::ui::key_bindings::ActionUseHook action_use{};

    /// What is open in the game now, which a binding's contexts are tested by.
    /// Null is nothing open: no binding answers.
    oa::ui::key_bindings::Contexts (*key_contexts)(void* context){};

    // -- The setup shown: mutators and brains ---------------------------------------

    /// Fills the setup shown, returning false when none shows. Null is
    /// false: the layer draws no button of a setup and opens no picker
    /// itself.
    bool (*setup_shown)(void* context, SetupShown& setup){};
    /// Requests the named download. Null when the game offers none.
    void (*get_room_package)(void* context, std::string_view control){};

    /// Returns the mutators chosen in the setup shown, top first, which the
    /// mutator picker opens on. Null is none.
    std::vector<oa::ui::mutator_picker::Chosen> (*chosen_mutators)(void* context){};

    /// Takes the set USE THESE handed, top first, for the setup shown. Null
    /// keeps nothing: the layer's Mutators button then opens a picker that
    /// can only be looked at.
    void (*set_mutators)(void* context, std::vector<oa::ui::mutator_picker::Chosen> set){};

    /// Takes the brain, level and options USE THIS handed for a seat of the
    /// setup shown. `every_seat` gives the choice to every computer player.
    /// Null keeps nothing.
    void (*set_brain)(
        void* context, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every_seat
    ){};

    // -- The game's own screens ---------------------------------------------------

    /// Returns the game's registry of screens, whose kit screens the layer
    /// opens by name. Null, or a null return, opens none.
    const ScreenRegistry* (*screen_registry)(void* context){};

    /// Opens, keeps or closes the screens on the layer that only this game
    /// has, each tick, after the layer's screens are laid out and before they
    /// tick. Null is a game without any.
    void (*keep_own_screens)(void* context){};

    /// Lists the controls of the screen shown, the game's and then the
    /// layer's, as the automation tree lists them. Null lists none: no focus
    /// ring is drawn.
    void (*automation_controls)(void* context, std::vector<AutomationControl>& controls){};
};

} // namespace oa::app
