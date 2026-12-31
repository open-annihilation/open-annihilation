// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/app/finish.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/touch.hpp"
#include "oa/ui/touch_hud.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa {
class AssetStore;
struct AssetData;
} // namespace oa

namespace oa::data::limits {
struct MapSide;
}

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::data::save_bank {
struct FileSink;
}

namespace oa::sim::script_vm {
class Vm;
}

namespace oa::netgame {
struct BitReader;
}

namespace oa::ui::engine_settings {
enum class EscapeStep : uint8_t;
}

namespace oa::kingdoms::netgame::match_status {
struct UnitStreamHooks;
}

namespace oa::kingdoms::present::surface {
class Frame;
}

namespace oa::kingdoms::sim::core::units {
struct UnitEnv;
}

namespace oa::kingdoms::sim::core::walk {
struct WalkHooks;
}

namespace oa::kingdoms::sim::orders {
struct GoalStore;
struct OrderQueueEnv;
} // namespace oa::kingdoms::sim::orders

namespace oa::kingdoms::sim::scenario {
struct ActiveMapScript;
}

namespace oa::kingdoms::ui::frontend::messages {
struct InterfaceSettings;
}

namespace oa::kingdoms::ui::screens_skirmish {
struct Battle;
}

namespace oa::kingdoms::ui::ingame_menus {
struct Menus;
}

namespace oa::kingdoms::app {

struct SkirmishFinish;

/// The same match and one-based player slots back setup, the finish wait and the score panel.
struct SkirmishMatch {
    /// Starts with the same rules in setup and when reading a saved position.
    SkirmishMatch();
    KingdomsMatchSettings rules{};
    KingdomsGame game{};
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    sim::scenario::mission_state::Mission mission{};

    /// Reads the sides from the current installation.
    bool load_sides(const AssetStore& store);
    /// Opens the local and opposing seats.
    void open_seats(int32_t local, int32_t opponent);
    /// Restores the terminal positions supplied by an input file.
    void resume(const AssetStore& store, const SkirmishFinish& match);
};

/// Gives a match the room's vacant seats. Each keeps the label and the empty
/// network id it had in the room, and the match keeps its own settings record.
/// @param[in,out] match seats of the match being prepared
/// @param room seats of the battle room
void take_vacant_seats(KingdomsGame& match, const KingdomsGame& room) noexcept;

struct GroundPicture;
struct PicturePace;

struct BattleKeyboard;
class LanRoom;
class GameSound;

/// Tells whether a seat the map script defeats loses its units: only a scenario's does.
[[nodiscard]] uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept;

/// Restores the local interface defaults before snapping the game clock.
/// @param[in,out] options keeps its operations and live speed
void reset_skirmish_interface(ui::frontend::messages::InterfaceSettings& options) noexcept;

/// Fixed rules shared by the battle room and the headless check.
/// @return the standard two-seat skirmish settings
[[nodiscard]] const KingdomsMatchSettings& skirmish_settings() noexcept;

/// Dispatches the map's frame event. A plain map has no work to do.
/// @param script the active map script
/// @param machine live script machine for a COB map
/// @return whether the frame handler completed without a script fault
[[nodiscard]] bool
tick_skirmish_map(const sim::scenario::ActiveMapScript& script, oa::sim::script_vm::Vm* machine);

/// Checks the assigned slot window after placement.
/// @param seat player receiving the start
/// @param slots complete match pool, including slot zero
/// @param type commander number in the selected catalogue
/// @return whether the seat has a living commander of that type
[[nodiscard]] bool has_live_commander(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept;

/// Live match stores read and written by received 0x2C owner unit-state records.
struct OwnerStream {
    sim::core::units::UnitEnv& env;
    sim::orders::GoalStore& goal_store;
    sim::orders::OrderQueueEnv& order_queue;
    sim::core::walk::WalkHooks& walk;
    std::string_view& load_failure;
    void* owner{};
    /// Advances a living unit with motion after the delta list finishes.
    void (*move)(void*, KingdomsUnit&){};
    /// Settles a living unit's ground height after the delta list finishes.
    void (*settle)(void*, KingdomsUnit&){};
    /// Applies the rotating full unit record at the end of the 0x2C payload.
    void (*full)(void*, KingdomsUnit&, oa::netgame::BitReader&){};
};

/// Builds the match's hooks for applying a sender's 0x2C unit-state stream.
/// @param[in,out] active live match stores updated by received deltas and full records
/// @return hooks bound to `active`
[[nodiscard]] netgame::match_status::UnitStreamHooks owner_stream(OwnerStream& active);

struct Campaign;
struct Launch;
struct ChapterLocation;
struct LiveBattle;
struct WarRoomScoreRead;
struct WarRoomScoreSeat;
struct SkirmishSides;
struct MenuEvent;
enum class BattleAction : uint8_t;

/// @param[in,out] battle active skirmish or chapter
/// @param launch supplies the running desktop's menu services
/// @return the menus bound to this match
ui::ingame_menus::Menus& live_battle_menus(LiveBattle& battle, const Launch& launch);

/// Closes the battle's own menu, with the exit box over it, and plays on.
/// @param[in,out] battle active match; one without an open menu is left as it is
/// @param[in,out] messages receives the battle's report
void close_battle_menu(LiveBattle& battle, std::vector<std::string>& messages);

/// Checks whether the battle dialog owns Escape.
/// @param battle active match
/// @return true while the menu is open
[[nodiscard]] bool battle_menu_open(const LiveBattle& battle);

/// The sound files the battle's panels name, with those of its own menu while it is open.
/// @param battle active match
[[nodiscard]] std::vector<std::string> battle_sounds(const LiveBattle& battle);

/// Tells whether a box of the battle's own has dimmed its picture.
/// @param battle active match
/// @return true while its menu, aims, diplomacy, late player, typed line or question is showing
[[nodiscard]] bool battle_dimmed(const LiveBattle& battle);

/// Tells whether the open battle menu takes the input, with neither Diplomacy
/// nor Control over it.
/// @param battle active match
[[nodiscard]] bool battle_menu_in_front(const LiveBattle& battle);

/// Returns the running match's record.
/// @param battle active battle
/// @return the record, or null before the battle has loaded
[[nodiscard]] const KingdomsGame* battle_game(const LiveBattle& battle);

/// Where a battle that shows a recording stands.
struct WatchedPlace {
    uint32_t tick{};
    bool finished{}; ///< the recording has played to its end
};

/// Returns how far a watched recording has come.
/// @param battle active battle
/// @return the place, or nothing for a battle that shows no recording
[[nodiscard]] std::optional<WatchedPlace> watched_place(const LiveBattle& battle);

/// Tells whether a watcher plays a battle's ticks and no seat is the player's own.
/// @param battle active battle
[[nodiscard]] bool battle_has_watcher(const LiveBattle& battle);

/// Has a battle that is about to show a recording begin part way through it.
/// The ticks before that place are played without a picture.
/// @param[in,out] battle a battle that has not been drawn yet
/// @param tick where it begins
void watch_battle_from(LiveBattle& battle, uint32_t tick);

/// Returns the speed the player set for the match.
/// @param battle active battle
/// @return the speed, or 0 before the battle has loaded
[[nodiscard]] int32_t battle_speed(const LiveBattle& battle);

/// Writes a new game speed over the battle, as the player moves the slider of the
/// options. The battle keeps its own speed until `set_battle_speed`.
/// @param[in,out] battle active battle, loaded
/// @param from the speed the slider stood at
/// @param to the speed it moved to
/// @return the speed the slider now stands for: `to` within what the battle allows
int32_t tell_battle_speed(LiveBattle& battle, int32_t from, int32_t to);

/// Plays the battle on at the speed the player accepted in the options. In a network
/// battle it changes for every player, as by the keys. It stays as it is where the keys
/// may not change it; `battle_speed` tells.
/// @param[in,out] battle active battle, loaded
/// @param speed 0 to 20, with 10 for normal
void set_battle_speed(LiveBattle& battle, int32_t speed);

/// Works out the digest of the match's state between two ticks: what the
/// report of the next tick gives as its "state", unless an order or another
/// player's message changes the match first.
/// @param battle active battle
/// @return the digest, or nothing before the battle has loaded
[[nodiscard]] std::optional<uint32_t> battle_digest(const LiveBattle& battle);

/// Returns a seat's side and colour as the match was started with them.
/// @param battle active battle
/// @param seat the seat's index
/// @return its record, or null for an empty seat or before the battle has loaded
[[nodiscard]] const KingdomsPlayerInfo* battle_seat(const LiveBattle& battle, std::size_t seat);

/// Returns the battle's panels that take input: a chapter's aims, the
/// battle's own menu or its exit question while one is open, else the panels
/// around the playfield with the controls last drawn on them.
/// @param battle active battle
/// @param[out] over whether it is one that covers the battle
/// @return the panels, valid until the battle's next step; none before they are drawn
[[nodiscard]] std::span<const oa::formats::gui::Widget>
battle_panels(const LiveBattle& battle, bool& over);

/// What a finger on the battle's frame needs to know of the battle under it.
struct BattleTouch {
    /// The top row of what the match draws along the bottom of the field: the build buttons
    /// where they show, else the bottom bar. 0 before either is drawn.
    int32_t floor{};
    bool panel_left{}; ///< the field starts right of the side panel, rather than at the edge
    bool on_panel{};   ///< the point is on the match's own panels, or a dialog takes every press
    bool placing{};    ///< a building waits for its site
};

/// Tells what is under a finger.
/// @param battle active battle
/// @param x the finger's column in the battle's frame
/// @param y its row
/// @return what is there, as the battle was last drawn
[[nodiscard]] BattleTouch battle_touch_at(const LiveBattle& battle, int32_t x, int32_t y);

/// Moves the battle's map with the fingers that drag it.
/// @param[in,out] battle active battle
/// @param dx the frame's pixels they moved to the right
/// @param dy the frame's pixels they moved down
void drag_battle_view(LiveBattle& battle, float dx, float dy);

/// Zooms the battle's map as two fingers spread or close, where the wheel zooms it.
/// @param[in,out] battle active battle
/// @param factor how much they spread, above 0
/// @param x the frame column of their middle
/// @param y its row
void pinch_battle_view(LiveBattle& battle, float factor, float x, float y);

/// Counts the local player's units by the group they are in.
/// @param battle active battle
/// @return the counts, all 0 before the battle has loaded
[[nodiscard]] oa::ui::touch_hud::GroupTally battle_groups(const LiveBattle& battle);

/// Returns the build buttons a press would work on now.
/// @param battle active battle
/// @return the selected builder's buttons as last drawn; none without one, and none while a
///     building waits for its site
[[nodiscard]] ui::touch::BuildMenu battle_build_menu(const LiveBattle& battle);

/// @param battle active match
/// @return whether a chapter's battle still waits under its aims
[[nodiscard]] bool battle_aims_open(const LiveBattle& battle);

/// Starts a chapter's battle that waits under its aims.
///
/// Any key does, a pad's button or a finger. The mouse does not.
/// @param[in,out] battle active match, with its aims open
/// @param event the player's input
/// @param[out] messages lines for the report
void take_aims_input(
    LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages
);

/// @param battle active match
/// @return whether a player with a result is asked to watch the others, or told to
[[nodiscard]] bool battle_question_open(const LiveBattle& battle);

/// Gives an event to the open question. Its answer lets the player watch or
/// ends the battle for that player.
/// @param[in,out] battle active match, with its question open
/// @param event the player's input
/// @param[out] messages lines for the report
void take_question_input(
    LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages
);

/// What the game information shows of a battle.
struct BattleInformation {
    const KingdomsMatchSettings& settings; ///< the settings the battle is played by
    std::string map;                       ///< the mission's or the map's name
    bool briefed{}; ///< the players of a network game may read the map's text
};

/// @param battle active match, which must outlive the result
/// @return what the game information shows of it
[[nodiscard]] BattleInformation battle_information(const LiveBattle& battle);

/// Covers a battle with the game information, or uncovers it. A covered battle
/// stands still unless others play in it.
/// @param[in,out] battle active match
/// @param covered whether the game information is over it
void cover_battle(LiveBattle& battle, bool covered);

/// Leaves the battle's menu out of the picture while another box lies over it.
///
/// The menu stays open, and the picture shows it again once it is let go.
///
/// @param[in,out] battle active match
/// @param hidden true while the other box is open
/// @param help hint for the focused settings button, empty for the installed buttons
void hide_battle_menu(LiveBattle& battle, bool hidden, std::string help);

/// Chooses what a press of Escape does in the battle on screen.
/// @param battle active match
/// @param opens_menu the Escape opens the game menu setting
/// @return the step; none while the battle takes no keys. battle_input() takes
///     every step but open_menu, which the caller answers with the menu
[[nodiscard]] oa::ui::engine_settings::EscapeStep
battle_escape_step(const LiveBattle& battle, bool opens_menu);

/// Tells whether a key goes down for an action, as the player's layout has it.
/// @param[in,out] battle active match
/// @param event the event
/// @param action the action's id
/// @param alone read the key as if Shift, Control and Alt were up
/// @return true for a press or a repeat of one of the action's keys
[[nodiscard]] bool battle_key_presses(
    LiveBattle& battle, const MenuEvent& event, std::string_view action, bool alone = false
);

/// The battle's console line is taking keys.
/// @param battle active match
/// @return true while its edit line is open
[[nodiscard]] bool battle_console_open(const LiveBattle& battle);

/// Tells whether the battle takes typed text: its console line, or the text of a
/// whiteboard's marker, is open.
/// @param battle the battle
/// @return true while the window is to give it text
[[nodiscard]] bool battle_takes_text(const LiveBattle& battle);

/// Tells how much of the frame's bottom edge the open console line covers.
/// @param battle active match
/// @return its height in the frame's pixels; 0 while it is closed
[[nodiscard]] int32_t battle_console_height(const LiveBattle& battle);

/// Carries the pointer through a dialog or a chapter load without issuing commands.
/// @param[in,out] battle match to resume at the new position
/// @param x cursor column
/// @param y cursor row
/// @param focused whether the game window has keyboard focus
void track_menu_pointer(LiveBattle& battle, int32_t x, int32_t y, bool focused);

/// Opens an in-progress battle and resolves its chapter before leaving the current game.
/// @param[in,out] battle new match to receive the saved chapter
/// @param story installed campaign catalogue
/// @param store mounted game files
/// @param path UTF-8 file selected in the saved game chooser
/// @return the chapter to play if the bank is ready
[[nodiscard]] std::optional<ChapterLocation> prepare_chapter_resume(
    LiveBattle& battle, const Campaign& story, const AssetStore& store, const char* path
);

/// Writes a running skirmish or chapter without opening the pause menu.
/// @param battle match that has finished at least its setup
/// @param path UTF-8 file selected in the saved game chooser
/// @param files where the complete bank goes; null writes the file alone, without a note
/// @return whether the complete bank was written
[[nodiscard]] bool save_match(
    LiveBattle& battle, const char* path, const oa::data::save_bank::FileSink* files = nullptr
);

/// The first weapon's range on a unit the started match loaded.
///
/// @param battle a match that finished setup
/// @param unitname the unit, matched without ASCII case
/// @return the range, or nothing when that unit or weapon is absent
[[nodiscard]] std::optional<int32_t>
match_weapon_range(const LiveBattle& battle, const char* unitname);

/// The range of the weapon that fills the last slot of the started match.
///
/// Slots are one-based, so the last slot equals the weapon table's length.
/// Nothing is returned when no unit's first weapon is that slot.
///
/// @param battle a match that finished setup
/// @return that range, or nothing when the slot is empty
[[nodiscard]] std::optional<int32_t> match_closing_weapon_range(const LiveBattle& battle);

/// The first weapon's name on a unit the started match loaded.
///
/// A name that fills the field has no trailing NUL. The returned text stops
/// at the first NUL, or at the end of the field.
///
/// @param battle a match that finished setup
/// @param unitname the unit, matched without ASCII case
/// @return the name, or nothing when that unit or weapon is absent
[[nodiscard]] std::optional<std::string>
match_weapon_name(const LiveBattle& battle, const char* unitname);

/// The priority of one grant in a builder's menu on the started match.
///
/// @param battle a match that finished setup
/// @param builder the builder, matched without ASCII case
/// @param product the granted unit, matched without ASCII case
/// @return the priority, or nothing when that grant is absent
[[nodiscard]] std::optional<double>
match_menu_priority(const LiveBattle& battle, const char* builder, const char* product);

/// Reports whether a saved game can be resumed by this build.
///
/// A file that does not open is refused. A file that holds a Resume account
/// is refused. A save in the original layout has no such account. A file is
/// also refused when it asks for more units, orders, squads, players or
/// features than a match holds.
///
/// @param path UTF-8 file selected in the saved game chooser
/// @return false when the file must be shown as corrupt
[[nodiscard]] bool resume_file_readable(const char* path);

/// What the player is told of a saved game that cannot be loaded: the label of
/// the game's own sentence, spelled as its text file spells it.
inline constexpr const char* damaged_save = "SAVED_GAME_CURRUPT";

/// Tells why the installed game cannot load a battle whose file is readable.
///
/// Asked before the running battle is left. A refusal in words of its own keeps
/// that battle, and damaged_save ends it, as the original does. The map
/// must be installed and have a start for each player, the features must lie on
/// it, each unit's script record must fit that unit's script, and the mod the
/// battle was played with must be the one this run plays.
///
/// @param path UTF-8 file that resume_file_readable accepts
/// @param store mounted game files
/// @param map the map's name, or the chapter's file name, without an extension
/// @param chapter whether the battle is a campaign's
/// @param profile the mod this run plays, or null
/// @return the message or its label, or empty when the battle may be loaded
[[nodiscard]] std::string saved_battle_problem(
    const char* path,
    const AssetStore& store,
    const std::string& map,
    bool chapter,
    const oa::data::mod_profile::ModProfile* profile
);

/// Opens a skirmish save and keeps its bank for the next match.
/// @param[in,out] battle new match to receive the bank
/// @param path UTF-8 file selected in the saved game chooser
/// @return the terrain path stored with the battle, when the bank is a skirmish
[[nodiscard]] std::optional<std::string>
prepare_skirmish_resume(LiveBattle& battle, const char* path);

/// Reports the move from the installed panel to the centre of the play area.
/// @param battle live desktop with its menu open
/// @return horizontal and vertical movement in pixels
[[nodiscard]] std::pair<int32_t, int32_t> battle_menu_shift(const LiveBattle& battle);

/// Gets the active command's pointer artwork.
/// @param battle live desktop
/// @return cursor sequence in the match archive
[[nodiscard]] std::string_view battle_cursor(LiveBattle& battle);

/// Returns the displayed cursor's animation index.
/// @param battle live match
/// @return zero before the first pulse
[[nodiscard]] int32_t battle_cursor_frame(LiveBattle& battle);

/// Names the cursor picture a window is about to show, when the cursor
/// report is on and the picture is not the one named last.
/// @param battle live match
/// @param sequence cursor sequence in the match archive
/// @param frame that sequence's animation index
/// @param[in,out] messages this frame's report lines; the battle's own
///     report was already collected for the frame
void report_battle_cursor(
    LiveBattle& battle, std::string_view sequence, int32_t frame, std::vector<std::string>& messages
);

/// Routes view keys, selection and movement to a running match.
/// @param[in,out] battle running match
/// @param event key or pointer input in the battle view
/// @param[out] messages selection and order reports
/// @return a request from the active dialog, if any
[[nodiscard]] BattleAction
battle_input(LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages);

/// The installed key for a command. An exact command wins. Otherwise the first
/// command that continues with a space, comma, semicolon or tab. Squad 1 does
/// not match squad 10.
///
/// @param battle the match whose key table is loaded
/// @param command the command text
/// @return the key code, or zero when the table has no such command
[[nodiscard]] int32_t installed_key_for_command(const LiveBattle& battle, const char* command);

/// Holds or releases Shift and Ctrl for the battle's own key and pointer path.
///
/// @param[in,out] battle the match
/// @param shift Shift is down
/// @param control Ctrl is down
void set_battle_modifiers(LiveBattle& battle, bool order_shift, bool select_shift, bool control);

/// Fills the order ring from the live selection. An empty selection greys every wedge.
/// Heal is offered only when every selected unit can build. Cloak needs a cloak cost.
///
/// @param battle the match
/// @return the wedges the selection can use
[[nodiscard]] oa::ui::touch_hud::RadialAvailability
battle_order_availability(const LiveBattle& battle);

/// The faction screen the battle loaded, such as `araingame`.
///
/// @param battle the match
/// @return the screen stem, or an empty string before the panels load
[[nodiscard]] const char* battle_faction_screen(const LiveBattle& battle);

/// Reserves the session that receives the loaded match after Start.
/// @param options active Kingdoms preferences
/// @param external_saves the launcher accepts both save and load requests
/// @param pace the window's pace, which must outlive the session; absent in a run with fixed steps
/// @param hacks the view's standard hacks as the player has them now
/// @return session with the player's command button and the other choices of the Interface page
[[nodiscard]] std::shared_ptr<LiveBattle> begin_battle(
    const platform::Options& options = {},
    bool external_saves = false,
    PicturePace* pace = nullptr,
    const oa::data::mod_profile::UiRules& hacks = {}
);

/// Marks a loaded campaign match won or lost and keeps a desktop for its result.
/// A load that stops before the first tick has the in-game panel, not the live controls.
/// @param[in,out] battle loaded match
/// @param won true when the chapter's forced result is a victory
/// @return false when the load kept no panel to host the result
[[nodiscard]] bool arm_campaign_result(LiveBattle& battle, bool won);

/// Takes the live desktop and borrows its standings after the banner expires.
/// @param[in,out] battle retains the players and rules until the result closes
/// @return the desktop, frozen frame and player resolver for this battle
[[nodiscard]] MatchFinish take_battle_finish(LiveBattle& battle);

/// Chooses the button for orders without changing the current selection.
/// @param[in,out] battle match receiving the player's clicks
/// @param left true for left-click orders and false for right-click orders
void set_battle_order_button(LiveBattle& battle, bool left) noexcept;

/// Takes the choices of the Interface page that differ from the last ones given. What the
/// console or the map's script changed since then stays: a script can show the clock.
/// @param[in,out] battle the battle, opened or not
/// @param chosen the choices; the button for orders and the game's speed are left out
void set_battle_interface(
    LiveBattle& battle, const ui::frontend::messages::InterfaceSettings& chosen
) noexcept;

/// Puts the view's standard hacks in effect in a battle. The countdown over a unit follows at
/// once; whether the monarch is selected counts as the battle opens.
/// @param[in,out] battle the battle, opened or not
/// @param hacks the hacks, with the player's own changes
void set_battle_hacks(LiveBattle& battle, const oa::data::mod_profile::UiRules& hacks);

/// Shows the words of a running match in another interface language.
/// @param[in,out] battle match whose panels and menus change
/// @param store mounted game data with the installed translations
/// @param language interface language, as the installation names it
void set_battle_language(LiveBattle& battle, AssetStore& store, const char* language);

/// Takes the Visual page's choices that differ from the last ones given, blood from the
/// match's next hit on. What a key or the console changed since then stays.
/// @param[in,out] battle match receiving the choices
/// @param visuals the choices
void set_battle_visuals(
    LiveBattle& battle, const ui::screens_options::BattleVisuals& visuals
) noexcept;

/// Lights a running match by the sun the graphics packs that are on give its map, from the
/// next picture on. The player's choice of packs is already in effect.
/// @param[in,out] battle match whose map takes the sun
void set_battle_sun(LiveBattle& battle);

/// Chooses the folder a running match writes its posters to.
/// @param[in,out] battle match that takes the console's poster command
/// @param folder the player's screenshots folder, made when the first poster is written
void set_battle_screenshots(LiveBattle& battle, const std::filesystem::path& folder);

/// Lists the live units of a recording when the player stops watching it.
/// @param battle battle that plays the recording
/// @return the tick reached and one line for each live unit
[[nodiscard]] std::string watched_units(const LiveBattle& battle);

/// Reads an earned result even when the player dismisses its banner early.
/// @param battle running match
/// @return victory, defeat or no result while play is still in progress
[[nodiscard]] std::optional<bool> battle_result(const LiveBattle& battle);

/// Copies each listed seat's score figures before the battle is released.
/// A seat is listed while it is occupied or it has built units.
///
/// @param battle the match
/// @param[out] seats listed seats, at most `capacity`
/// @param capacity how many seats `seats` can hold
/// @param[out] local_seat the match's local seat; may be null
/// @param[out] link_flags the match's link flags; may be null
/// @param[out] finish_clock the match's finish clock; may be null
/// @return how many listed seats were copied
[[nodiscard]] int32_t read_war_room_scores(
    const LiveBattle& battle,
    WarRoomScoreSeat* seats,
    int32_t capacity,
    uint8_t* local_seat,
    uint16_t* link_flags,
    int32_t* finish_clock
);

/// Draws the battle as it stands for the back of a message box: no unit's card, and
/// nothing in the help box.
/// @param[in,out] battle running match, drawn before
/// @param store mounted game files
/// @param[out] frame shell picture
/// @return error text, empty on success
[[nodiscard]] std::string draw_behind_message(
    LiveBattle& battle, AssetStore& store, oa::kingdoms::present::surface::Frame& frame
);

/// Runs the live match and draws its next frame.
/// @param[in,out] battle running match
/// @param[out] victory local result once the match ends
/// @param store mounted game files
/// @param[out] frame shell picture
/// @param fixed use one simulation tick per frame for recorded input
/// @param[out] messages events raised during play
/// @return error text, empty on success
[[nodiscard]] std::string step_battle(
    LiveBattle& battle,
    std::optional<bool>& victory,
    AssetStore& store,
    present::surface::Frame& frame,
    bool fixed,
    std::vector<std::string>& messages
);

/// Loads the unit names, agrees them with the other players and takes the
/// room's map from its host. A player without the host's map does this before
/// the match is read. The match start then goes on from the agreed names.
/// @param store mounted game files
/// @param[in,out] lan the started room
/// @param map the room's map, as its host named it
/// @param user_folder where the map is kept, in Maps
/// @param mutators the room's mutators
/// @param mutators_folder the installed mutator packages
/// @param no_mutators play none
/// @param seed the run's seed, if one was given
/// @param played_profile the mod profile this run plays, or null; the mutators are applied to it
/// @return empty once the map is saved, or why the match cannot start
[[nodiscard]] std::string fetch_network_map(
    AssetStore& store,
    LanRoom& lan,
    const std::string& map,
    const std::filesystem::path& user_folder,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::filesystem::path& mutators_folder,
    bool no_mutators,
    std::optional<uint32_t> seed,
    const oa::data::mod_profile::ModProfile* played_profile
);

/// Checks the seats, definitions and empty unit pool before match start.
///
/// @param store the mounted installation
/// @param lan connected battle room, null for a local match
/// @param keyboard live keys from the window or input script
/// @param terrain_path terrain name inside the archive or map package
/// @param terrain_file selected terrain bytes retained until the world has loaded
/// @param metadata map description
/// @param terrain decoded Kingdoms map
/// @param first local start marker in cells
/// @param second computer start marker in cells, absent for a campaign
/// @param display_width width of the battle display in pixels
/// @param display_height height of the battle display in pixels
/// @param ticks number of ticks requested after placement
/// @param[out] loading_frame the loading dialog during setup
/// @param[out] picture selected renderer and output pixels, null without a presenter
/// @param[out] snapshot last desktop drawn, null for simulation alone
/// @param[out] out setup facts, digest and pending calls
/// @param[out] completed whether both starting units and the entire tick budget were verified
/// @param seed explicit seed for both generators, including zero
/// @param give_orders move the mission unit to its objective or the skirmish commander inward
/// @param trace_digest destination for the tick trace, empty for none
/// @param sound_device session audio, null for silent playback
/// @param sides requested player and computer names, null for the default seats
/// @param solo_rules solo skirmish settings, null for the standard rules
/// @param language interface language for loading and battle captions
/// @param battle the edited room, null for fixed or campaign starts
/// @param[out] live owner of the match after setup, absent for bounded replays
/// @param story chapter being loaded, empty for skirmish
/// @param source mission description including the placement tables
/// @param mutators the player's chosen mutators, top first; a resume replaces this
/// @param mutators_folder the Mutators folder a saved loadout is resolved from
/// @param no_mutators play none, including a loadout a resume would apply
/// @param played_profile the mod profile this run plays, or null; a save records it,
///        and a resume refuses a save played with another mod
/// @param map_side the played profile's side, or null for the side the original game ships
/// @param brain_match two library specs, empty for the computer player
/// @param user_folder where Kingdoms keeps saves and fetched maps
/// @param packages_folder the folder that holds the installed brains and key layouts
/// @param map_name the map name the brain-match report prints
/// @param brain_levels one level for each brain-match seat, empty for the default
/// @return a data error, empty when setup was checked
[[nodiscard]] std::string check_match(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& terrain_path,
    AssetData terrain_file,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker* second,
    uint32_t display_width,
    uint32_t display_height,
    std::size_t ticks,
    present::surface::Frame& loading_frame,
    std::optional<present::surface::Frame>* snapshot,
    std::ostream& out,
    bool& completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    Campaign* story,
    std::string_view source,
    bool give_orders = false,
    GroundPicture* picture = nullptr,
    LiveBattle* live = nullptr,
    const SkirmishSides* sides = nullptr,
    LanRoom* lan = nullptr,
    GameSound* sound_device = nullptr,
    const KingdomsMatchSettings* solo_rules = nullptr,
    const std::string& language = {},
    const ui::screens_skirmish::Battle* battle = nullptr,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators = {},
    const std::filesystem::path& mutators_folder = {},
    bool no_mutators = false,
    const oa::data::limits::MapSide* map_side = nullptr,
    std::string_view brain_match = {},
    const std::filesystem::path& user_folder = {},
    std::string_view map_name = {},
    std::string_view brain_levels = {},
    const oa::data::mod_profile::ModProfile* played_profile = nullptr,
    const session::demo::Watch* watch = nullptr,
    const ui::screens_options::BattleVisuals& visuals = {},
    WarRoomScoreRead* scores = nullptr,
    const std::filesystem::path& packages_folder = {}
);

} // namespace oa::kingdoms::app
