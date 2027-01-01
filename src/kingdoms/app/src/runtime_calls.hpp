// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu side of the Kingdoms runtime, as its runtime_*.cpp files share
// it: the setup or book kept under a paused battle, the names those files
// use for the screens' namespaces, and the functions more than one of them
// calls. Those functions sit in oa::kingdoms::app::runtime_calls, a named
// internal namespace: they are the runtime's own and no other file of the
// game calls them. A using-directive brings the namespace into
// oa::kingdoms::app, as an anonymous namespace is brought in, so every body
// calls them by their plain names. A function only one file calls stays in
// that file's anonymous namespace. Only the runtime_*.cpp files include this
// header.
#pragma once

#include "unit_ceiling.hpp"

#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/ui/screens_hud.hpp"
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/kingdoms/data/mods/archive_mount.hpp"
#include "oa/kingdoms/data/mods.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/pipeline.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/flash3/atlas.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/machine.hpp"
#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/app/shell/settings_store.hpp"

#include "campaign.hpp"
#include "cinema.hpp"
#include "game_sound.hpp"
#include "input_script.hpp"
#include "lan.hpp"
#include "match_end.hpp"
#include "match_state.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "menu_panels.hpp"
#include "run_frames.hpp"
#include "runtime.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"
#include "window.hpp"

#include "oa/app/shell/extension.hpp"
#include "oa/app/shell/game_hooks.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/base/sha256.hpp"
#include "oa/ui/toolkit/controls.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/cursor.hpp"
#include "oa/kingdoms/app/extension_list.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room_controls.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/shell.hpp"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/data/replays/replays.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/netgame/recorder_commands.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/ingame_menus/settings_rows.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/engine_settings/escape.hpp"
#include "oa/ui/replay_shelf/export.hpp"
#include "oa/platform/system.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
struct EngineServices;
struct SetupShown;
} // namespace oa::app

namespace oa::ui::mutator_picker {
struct Chosen;
} // namespace oa::ui::mutator_picker

namespace oa::ui::oa_layer {
struct BrainListHold;
struct MutatorListHold;
} // namespace oa::ui::oa_layer

namespace oa::kingdoms::app {

struct RecordingKeyframes;
struct BrainLabSeating;

/// Returns the battle's frame, with the card's picture in it where the card
/// drew the battle: what mixes with the frame, or keeps it, needs all of it.
///
/// @param[in,out] runtime the running session, which shows the frame
/// @return its frame
inline present::surface::Frame& whole_battle(Runtime& runtime) {
    if (runtime.showing_battle)
        runtime.ground.settle(*runtime.frame);
    return *runtime.frame;
}

/// Returns the battle's frame as whole_battle() does, without the cursor: a menu or a
/// box over the battle draws its own.
///
/// @param[in,out] runtime the running session, which shows the frame
/// @return its frame
inline present::surface::Frame& battle_without_cursor(Runtime& runtime) {
    if (runtime.showing_battle)
        runtime.under_cursor.put_back(*runtime.frame);
    return whole_battle(runtime);
}

/// The setup or book under the match, and the last battle frame under F2.
struct PausedBattle {
    std::shared_ptr<MenuInput> menu;
    oa::formats::gui::Widget panel;
    std::unique_ptr<Campaign> story;
    present::surface::Frame background;
    bool room, setup;
    bool dimmed{}; ///< a box of the battle's own had dimmed the frame

    /// Takes the menu, the panel, the book and the frame from the runtime, which
    /// stops showing the battle.
    explicit PausedBattle(Runtime& runtime)
        : menu(std::move(runtime.menu)), panel(std::move(runtime.panel_root)),
          story(std::move(runtime.story)), background(battle_without_cursor(runtime)),
          room(runtime.in_room), setup(runtime.in_setup),
          dimmed(runtime.battle && battle_dimmed(*runtime.battle)) {
        runtime.showing_battle = false;
    }

    /// Gives the runtime back what the constructor took, and shows the battle again.
    void restore(Runtime& runtime) {
        runtime.menu = std::move(menu);
        runtime.panel_root = std::move(panel);
        runtime.story = std::move(story);
        runtime.in_room = room;
        runtime.in_multiplayer = room;
        runtime.in_setup = setup;
        runtime.showing_battle = true;
        // The options dialog may have changed the visuals while the match was paused.
        if (runtime.battle)
            set_battle_visuals(
                *runtime.battle, oa::kingdoms::ui::screens_options::battle_visuals(runtime.options)
            );
    }
};

namespace runtime_calls {

namespace multiplayer = oa::kingdoms::ui::screens_multiplayer;
namespace campaign = oa::kingdoms::ui::screens_campaign;
namespace gaf = oa::formats::gaf;
namespace fnt = oa::formats::fnt;
namespace fonts = oa::kingdoms::ui::text::fonts;
using campaign::Screen;
using ui::screens_loadsave::Chooser;
using ui::screens_loadsave::SaveMode;
using ui::screens_loadsave::SaveRequest;
using ui::screens_loadsave::SaveSession;
namespace game_switch = oa::ui::game_switch;
namespace settings = oa::ui::settings;
namespace setup = oa::kingdoms::ui::screens_skirmish;
namespace menus = oa::kingdoms::ui::screens_ingame_menus;
namespace battle_screens = oa::kingdoms::ui::screens_hud;
using menus::Destination;
namespace options = oa::kingdoms::ui::screens_options;
namespace prefs = oa::platform::preferences;
namespace output = oa::kingdoms::present::output;
using oa::kingdoms::present::surface::Frame;

/// The folder the main menu's picture list is read from.
constexpr std::string_view kPictureFolder = "anims/";

/// The installed solo battle menu opened from Play the Machine.
constexpr const char* kSkirmishScreen = "battlemenusingle";

// Defined in runtime.cpp.

/// Keeps the problem the run reports when it ends.
void fail(Runtime& runtime, std::string problem);

/// @return the id of the mod this run plays, empty for none
std::string played_mod(const Runtime& runtime);

/// Returns the player's folder, which the Library installs packages in.
///
/// Every game reads the same one. Kingdoms keeps saves and recordings in a
/// folder of its own.
std::filesystem::path packages_folder(const Runtime& runtime);

/// Lists the folders a saved game or Settings may choose from.
///
/// @param runtime the run
/// @return the folders, with the one in play first
std::vector<std::filesystem::path> mod_folders(const Runtime& runtime);

/// Gives Settings the mods it offers: those the Library installed, and those
/// the player placed in the Mods folder of Kingdoms' own files.
///
/// @param[in,out] runtime the run, whose folders are set
void list_mods(Runtime& runtime);

/// Returns the Keys folder the player's key layouts are installed in.
std::filesystem::path keys_folder(const Runtime& runtime);

/// Runs Kingdoms from its launch, with the extensions the program was
/// started with, and returns the exit status.
int started(
    const Launch& launch,
    oa::ui::game_switch::GameServices& services,
    const ExtensionList* active_extensions
);

// Defined in runtime_present.cpp.

/// Draws the picture the screen's first control names for the state it
/// opens in: one frame of a sequence in a picture list, each of its layers.
bool draw_background(Runtime& runtime, const oa::formats::gui::Widget& root);

/// The setup dialog and its caller each occupy the whole menu canvas.
bool setup_visible(const Runtime& runtime);

/// Report and announce only the buttons that the main menu can display.
bool main_buttons_visible(const Runtime& runtime);

/// Draws the menu as it is now into `composed`: the background, then the
/// controls in the states the pointer left them in, the help line showing
/// its text.
bool compose_menu(Runtime& runtime);

/// A battle is about to load: the menu's figure clips, its button icons and the
/// pictures of the screens behind it go, and are read again when those screens
/// are next drawn.
void release_menu_pictures(Runtime& runtime);

/// Puts the menu with the cursor at the pointer into the presented frame.
bool draw_pointer(Runtime& runtime);

/// Returns the game's cursor in a picture of its own, its hotspot at the
/// centre, or null once drawing it has failed the run.
const Frame* cursor_picture(Runtime& runtime);

/// Gives the Kingdoms cursors as the shared cursor drawing reads them
/// (oa/present/drawing/cursor.hpp). A cursor's number is the place of its
/// sequence in `anims/cursors.gaf`, from 0: a caller that holds a sequence
/// name, as the battle's chooser does, asks cursor_number() for it. `tick`
/// is the frame of that sequence. The picture is the frame's 1-5-5-5
/// samples, trimmed to what the frame draws, with the colour key of a clear
/// sample and the hot spot the pointer's point takes.
///
/// @param runtime the run, whose files and picture cache the frames are read
///     through; it holds the samples until the next frame is asked for
/// @return the set; its context is `runtime`
[[nodiscard]] oa::present::CursorSet cursor_set(Runtime& runtime);

/// Shows the pointer's cursor as the system pointer when the player's
/// hardware-cursor setting asks for it, and hides the system pointer when it
/// does not. An open options dialog's own box is the setting while it is open.
///
/// @param runtime the run and its window
/// @param sequence the cursor sequence the pointer shows now
/// @param frame that sequence's animation index
/// @return true when the game still draws the cursor itself: the setting is
///     off, there is no window, or the system refused the cursor
bool present_pointer_cursor(Runtime& runtime, std::string_view sequence, int32_t frame);

/// The game hooks' step: steps the battle on screen.
bool step_game(void* context);

/// The game hooks' produce_frame: writes the report and the pending lines,
/// and presents the frame in the window.
void produce_frame(void* context);

// Defined in runtime_events.cpp.

/// The menu's event for a device event of a run without a window, whose
/// points are in the game's space; false for one the menu does not take.
bool headless_event(
    Runtime& runtime, const oa::app::automation::InputEvent& event, MenuEvent& made
);

/// Puts the player's choice of graphics packs and shader packages in effect, for the next
/// picture that is bound. A run calls it before it loads a battle, so that nothing turned off
/// is read, its map's sun included.
void apply_pack_choices(const oa::ui::engine_settings::EngineSettings& settings);

/// Gives a battle the player's camera settings, key layout and screenshots folder before its
/// first step or event.
void ready_battle_input(Runtime& runtime);

/// Takes one event on the main menu, a panel, a dialog or the setup.
bool take_menu_input(Runtime& runtime, const MenuEvent& event);

/// What one menu event leaves for the rest of the frame.
struct MenuAftermath {
    bool stop{}; ///< the cinema quit, or a problem: the frame returns false
    bool done{}; ///< the menu finished: take no further event this frame
};

/// The tour, an Open Annihilation page and the menu's reports, after one event.
///
/// @param[in,out] runtime the run
/// @param screen_before the open page before the event
/// @return whether the frame stops or the menu is finished
MenuAftermath settle_menu_event(Runtime& runtime, const std::string& screen_before);

/// Gives one event to the menu and does what the frame does after every event.
/// A mouse move the pad's own pointer placement made is not the player's.
///
/// @param[in,out] runtime the run
/// @param event the event
/// @param[in,out] changed set when the menu changed
/// @return whether the frame stops or the menu is finished
MenuAftermath deliver_menu_event(Runtime& runtime, const MenuEvent& event, bool& changed);

/// Ends the run on a main menu exit, a confirmed battle exit or a game switch.
bool finished(const Runtime& runtime);

/// The game hooks' receive_input: takes this frame's events for the menu or
/// the battle.
bool receive_input(void* context);

// Defined in runtime_campaign.cpp.

/// Paints the selected row behind its caption, across the list's template width.
void highlight_row(Frame& frame, int32_t x_start, int32_t width, const campaign::Widget& field);

/// Draws the selected chapter or dialog using the same pictures and fonts as the menu.
bool compose_adventure(Runtime& runtime);

/// The profile dialog the open book asked for.
const char* campaign_chooser(const Runtime& runtime);

/// Rebinds the desktop after a book or dialog change. Lists draw their visible rows only.
void bind_adventure(Runtime& runtime);

/// Loads the displayed chapter and its orders together.
bool show_chapter(Runtime& runtime);

// Defined in runtime_campaign_packs.cpp.

/// Reads the installed campaigns and shows their tables to the book.
void open_campaign_packs(Runtime& runtime);

/// Takes the installed campaigns' files away when the book closes.
void close_campaign_packs(Runtime& runtime);

/// Shows an installed campaign's files. A book of the game's own needs none.
/// @param table the book's file
/// @return why the campaign cannot be played, for the player; empty when it can
[[nodiscard]] std::string show_campaign_pack(Runtime& runtime, std::string_view table);

/// @param table a book's file
/// @return an installed campaign's title, empty for a book of the game's own
[[nodiscard]] std::string campaign_pack_title(const Runtime& runtime, std::string_view table);

/// Lays an installed campaign's picture over the open book's chapter picture.
/// @param book the book's panel
/// @param[in,out] frame the frame the panel is drawn in
void draw_campaign_picture(Runtime& runtime, const campaign::Widget& book, Frame& frame);

/// @return the closing text of an installed campaign whose last chapter was just won,
/// empty otherwise
[[nodiscard]] std::string campaign_closing(const Runtime& runtime);

/// Plays one of the campaign's films over the whole screen, with the menu's
/// music held. A film the installation lacks is passed over.
/// @param path installed movie name, null or empty for none
/// @return OA_KINGDOMS_MOVIE_PLAYED at its end, OA_KINGDOMS_MOVIE_INTERRUPTED
/// when a key skipped it, zero when it could not be opened
int32_t play_campaign_film(Runtime& runtime, const char* path);

/// Moves the selection in the campaign book or map list.
bool choose_row(
    Runtime& runtime, KingdomsListBox& list, std::string_view label, const MenuEvent& event
);

/// Hands the selected mission to the same terrain and battle owner as skirmish.
/// The side's film and the mission's play first, unless Proceed after a defeat
/// has just shown them.
/// @param[in,out] runtime the run with the chosen chapter
/// @param saved the save the mission goes on from, or null to begin it
/// @param mutators the mutators it plays, or null for those the launch named
/// @return whether the game can continue
bool start_chapter(
    Runtime& runtime,
    const char* saved = nullptr,
    const std::vector<oa::data::mutators::ResolvedMutator>* mutators = nullptr
);

/// Types the letters of a window's text that no key gives in the campaign player's name.
///
/// @param text the window's UTF-8 text
/// @return true when a letter was typed
bool type_campaign_name(Runtime& runtime, std::string_view text);

/// Gives the adventure its keys and the toolkit's completed button clicks.
bool adventure_input(Runtime& runtime, const MenuEvent& event);

/// Names the screen that takes input.
void log_screen(Runtime& runtime);

/// Walks the selected book, then the Iron Plague when both books are requested.
bool walk_campaigns(Runtime& runtime);

// Defined in runtime_frontend_host.cpp.

/// Converts the install's Atlas and opens it, or says why it cannot.
///
/// @param runtime the running session; its install is only read
void open_darien_atlas(Runtime& runtime);

/// Opens the main menu, or the earlier one; false when it cannot be opened.
bool open_main_menu(Runtime& runtime, bool earlier);

/// Restores the installed panel that owns the map or profile choice.
void bind_caller(Runtime& runtime);

/// Opens the screen that calls the network or setup map; false when it
/// cannot be opened.
bool open_caller(Runtime& runtime, std::string_view name, bool viewer);

/// The player's Open Annihilation folder of a run that `--user-folder` gives none: beside the file
/// `--preferences-file` named, else in the Documents folder.
std::filesystem::path
unnamed_user_folder(const std::optional<std::filesystem::path>& preferences_file);

/// The folder the player's saved games are kept in: Saves in the folder `--user-folder` named,
/// else Saves in the game's own folder inside the player's Open Annihilation folder. The demo has a
/// folder of its own there.
std::filesystem::path player_saves_folder(const Runtime& runtime);

/// The folder with one folder for each player, for the campaigns' progress and saved chapters.
/// It is the saved games' folder, the demo's own in the demo, or the one a launch isolates.
std::filesystem::path campaign_players_folder(const Runtime& runtime);

/// Plays the film the menu session selected and records how it ended.
bool play_menu_film(Runtime& runtime, const menu::Selection& choice);

/// Open the selected resource above the menu. Keep the previous desktop
/// until the player returns, including the first visit to the book.
bool open_choice(Runtime& runtime, const menu::Selection& choice);

/// Names the panel a battle's menu returns to: the battle room's, the
/// campaign book's or the solo battle menu's.
const char* battle_parent(const Runtime& runtime);

/// Delivers the choice after the desktop has released the clicked button.
bool follow_dialog(Runtime& runtime, std::string_view button);

/// Shows the main menu again, with a menu input of its own.
void main_menu(Runtime& runtime);

/// Leaves the skirmish room or the campaign's book, with any battle played from it
/// already released, for the main menu.
void leave_to_main_menu(Runtime& runtime);

/// Receives an installed list's second press. Headless events have a frame
/// clock, while a pointer in a window carries the device's click count.
bool double_click(Runtime& runtime, const MenuEvent& event, size_t child);

// Defined in runtime_skirmish_host.cpp.

/// Opens a room from Play the Machine or a dialog requested by the input script.
bool open_setup(Runtime& runtime, std::string_view name);

/// Puts the two `--brain-sides` seats on the sides they name.
///
/// Seat 1 plays the skirmish's own side and seat 2 its opponent's, numbered
/// as the game's side list numbers them. A side the list does not have, or
/// one with no monarch to start with, is refused before the map is read:
/// the match says which and the run ends. Left out, the seats keep sides 0
/// and 1.
bool seat_brain_sides(Runtime& runtime);

/// The pace a battle shares with the menus, or null for a run without a window, whose battles
/// step at a fixed pace.
PicturePace* live_pace(Runtime& runtime);

/// Reads the installed captions shared by the battle and connection screens.
bool prepare_captions(Runtime& runtime);

/// Shows the selected instance using the list row and labels from the installed screen.
void show_listing(Runtime& runtime);

/// Tells a player once when the room's map cannot be played: a guest without it or with
/// another release of its map pack, or a host whose guest plays the original game before a
/// pack's map. A guest without a map that is in no pack can still ready and receive it when
/// the match loads.
/// @param[in,out] runtime the run with the room or View Map open
/// @return false when the message cannot be shown
bool report_missing_map(Runtime& runtime);

/// Opens the room's map box or refreshes the guest's open viewer.
///
/// @param runtime the run, with the room open
/// @return false when the box cannot be opened
bool open_room_map(Runtime& runtime);

/// Lists the maps a network game's host can choose: the installed ones by
/// name, then the packages by file name, with those other players have sent.
bool list_room_maps(Runtime& runtime);

/// Re-reads the installed maps on returning from the Library to a room.
/// @param[in,out] runtime the running session
void refresh_room_maps(Runtime& runtime);

/// Checks the room's installed pack list or the game's own map files.
/// @param runtime the session
/// @param name the map the host advertised
/// @return whether the player can view this map
bool room_map_present(const Runtime& runtime, std::string_view name);

/// Lets a room ask which of those maps have a script.
void bind_map_scripts(Runtime& runtime, LanRoom& room);

/// Fills the seats and the match rules of the network room. The screen gives their positions in panel
/// coordinates, even inside a group or the map list.
bool prepare_setup(Runtime& runtime);

/// Gives ordinary desktop events to the room. Only a notification changes page.
bool take_setup_input(Runtime& runtime, const MenuEvent& event);

// Defined in runtime_setup_pickers.cpp, in a build with the OA layer.

/// Returns the mod this run plays, as the pickers and the Library compare
/// and name it.
///
/// @param runtime the running session
/// @return the mod; an empty id for the original game
[[nodiscard]] oa::ui::library::PlayedMod listed_mod(const Runtime& runtime);

/// Reads the folder of installed brains again, for a brain picker that opens
/// away from a battle room.
///
/// @param[in,out] runtime the running session
void list_brains_again(Runtime& runtime);

/// The battle rooms whose setup can be changed.
enum class BattleRoom : uint8_t {
    none,     ///< another screen, or something covers the room
    skirmish, ///< the room of Play the Machine
    network,  ///< the room of a network game
};

/// Tells which battle room the menu's picture is of, also with the Options or the load box
/// over it.
///
/// @param runtime the running session
/// @return the room
[[nodiscard]] BattleRoom drawn_room(const Runtime& runtime);

/// Tells which battle room is on screen with nothing over it.
///
/// @param runtime the running session
/// @return the room
[[nodiscard]] BattleRoom shown_room(const Runtime& runtime);

/// Returns the OA layer's buttons over the battle room on screen.
///
/// The layer lists them while no match shows and is not asked during one, so
/// what it listed last is no answer: a room that a battle, a dialog or another
/// screen has replaced has none.
///
/// @param runtime the running session
/// @return the buttons in the order Tab visits them, until the layer next lists them
[[nodiscard]] std::span<const pad_menus::Stop> setup_buttons(const Runtime& runtime);

/// Fills the battle room shown: where its Mutators and brain buttons stand
/// and what its computer players have (GameSurface::setup_shown).
///
/// The Brains folder is listed as a room opens, so a brain the Library
/// installed since is there. Without an installed brain no seat has a button.
///
/// @param[in,out] runtime the running session
/// @param[out] shown the room's setup
/// @return false when no battle room shows
bool room_setup_shown(Runtime& runtime, oa::app::SetupShown& shown);

/// Draws the buttons of the open battle room in the room's own look, with the game's
/// letters. More maps stands beneath the map list and Mutators beneath the settings, each
/// on a copy of the plate under the room's help line. The one the pointer is on is
/// brighter, and its words move while it is held. Mutators has a lamp too, lit while the
/// room has a mutator. Each computer player has an arrow at the right of its row, dim when
/// another machine chooses its brain. A box over the room leaves them in the picture,
/// though they take no press until it closes.
///
/// @param runtime the running session
/// @param[in,out] frame the room's picture
/// @return empty, or why a picture or a font could not be read
[[nodiscard]] std::string draw_room_buttons(Runtime& runtime, Frame& frame);

/// Names the brain of the computer player whose arrow the pointer or the focus is on, for the
/// room's help line.
///
/// @param runtime the running session
/// @return the brain and its level; empty when neither is on an arrow
[[nodiscard]] std::string room_brain_help(Runtime& runtime);

/// Notes which computer player's arrow the pointer is on, one of another machine included.
///
/// @param[in,out] runtime the running session
/// @param x the pointer in the room's pixels
/// @param y the pointer in the room's pixels
/// @return true when the room's help line changes
bool point_at_room_brain(Runtime& runtime, int32_t x, int32_t y);

/// Returns the mutators of the room shown, for the lamp on its button.
///
/// @param runtime the running session
/// @return the set; on a guest's machine the host's
std::vector<oa::ui::mutator_picker::Chosen> room_mutators(const Runtime& runtime);

/// The last solo choice belongs to this game even when the settings file is shared.
inline constexpr std::string_view skirmish_mutators_key =
    "open-annihilation.kingdoms.mutators.skirmish";

/// Opens the picker on the chosen set or, in an empty setup, the last set played.
/// @param runtime the running session
/// @return the selection to show, without applying it
std::vector<oa::ui::mutator_picker::Chosen> picker_mutators(const Runtime& runtime);

/// Takes the set USE THESE handed (GameSurface::set_mutators).
///
/// The next match of a battle room plays it. The host of a network room
/// sends it to the guests already there, who agree to it again. A set that
/// cannot be read leaves the room's as it was.
///
/// @param[in,out] runtime the running session
/// @param set the set, top first
void set_room_mutators(Runtime& runtime, const std::vector<oa::ui::mutator_picker::Chosen>& set);

/// Takes the choice USE THIS handed (GameSurface::set_brain).
///
/// @param[in,out] runtime the running session
/// @param slot the seat
/// @param choice the brain, its level and its options
/// @param every_seat gives the choice to every computer player
void set_room_brain(
    Runtime& runtime, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every_seat
);

/// Gives the OA layer's brain picker the installed brains.
///
/// @param[in,out] runtime the running session, which keeps the feeds
/// @param[in,out] engine the services
void fill_brain_feed(Runtime& runtime, oa::app::EngineServices& engine);

/// Returns what the mutator picker's list keeps (EngineServices::mutator_list_hold).
///
/// @param[in,out] runtime the running session
/// @return its catalogue and pictures
oa::ui::oa_layer::MutatorListHold& mutator_list_hold(Runtime& runtime);

/// Returns what the brain picker's list keeps (EngineServices::brain_list_hold).
///
/// @param[in,out] runtime the running session
/// @return its pictures
oa::ui::oa_layer::BrainListHold& brain_list_hold(Runtime& runtime);

// Defined in runtime_save_chooser.cpp.

/// Takes the one load requested before restarting with another mod.
///
/// @param[in,out] runtime the newly opened game
void resume_switched_save(Runtime& runtime);

/// Offers the built-in player for a save's missing or failing brains.
///
/// @param[in,out] runtime the run, which loads the save or shows the list again
/// @param path the saved skirmish
/// @param failed the players whose brain is installed but does not start
/// @return false when every brain is available
bool offer_built_in(
    Runtime& runtime, const std::filesystem::path& path, std::vector<int32_t> failed
);

/// Keeps why a chosen save is not loaded, for the box shown once the chooser closes.
///
/// As in the original, a file that cannot be loaded ends the battle, the room or the book
/// it was chosen in, and the box stands over the main menu. A refusal in this engine's own
/// words, such as a map that is not installed, leaves the screen as it was.
///
/// @param[in,out] runtime the run, which also reports the message
/// @param message the text, or its label in the game's text file
void refuse_save(Runtime& runtime, std::string message);

// Defined in runtime_skirmish_start.cpp.

/// Opens the campaign book from the menu or to resume a saved chapter.
///
/// @param[in,out] runtime the running session
/// @param selection the menu choice, empty for a saved chapter
/// @return whether the screen opened
bool open_story(Runtime& runtime, const menu::Selection& selection);

/// Load a skirmish bank and leave the match ready at its saved tick.
///
/// A save that cannot be loaded is refused with refuse_save.
/// @param[in,out] runtime the running session
/// @param path the saved skirmish
/// @param failed seats whose installed brains the player agreed to replace
void resume_skirmish(Runtime& runtime, const char* path, std::span<const int32_t> failed = {});

/// Loads the map and seats chosen in the room for Play.
/// @param[in,out] runtime the run with the edited room
/// @return whether the game can continue
bool start_skirmish(Runtime& runtime);

/// Offers to forget the mutators of an interrupted game at the first menu.
/// @param[in,out] runtime the running session
void offer_mutator_crash(Runtime& runtime);

/// Starts a fresh skirmish from a room no screen edited, and shows it.
///
/// @param[in,out] runtime the run, with no battle; its seed is the match's
/// @param room the map, the rules and the seats, the first one this player's
/// @return empty when the battle shows, or why it did not start
[[nodiscard]] std::string
start_room_battle(Runtime& runtime, std::shared_ptr<const ui::screens_skirmish::Battle> room);

/// Starts a battle that nobody plays, without mutators, and shows it.
///
/// The map must be mounted when it is a pack's. The run's seed is the match's.
/// @param[in,out] runtime the run, with no battle
/// @param room the map, the rules and the seats, every one a computer player's
/// @param step plays the ticks of a frame (LiveBattle::Watcher::step)
/// @param context passed to `step`
/// @param brains what the seats' brains are seated with; it outlives the battle
/// @return empty when the battle shows, or why it did not start
[[nodiscard]] std::string start_watched_battle(
    Runtime& runtime,
    std::shared_ptr<const ui::screens_skirmish::Battle> room,
    bool (*step)(void* context, LiveBattle& battle, bool fixed),
    void* context,
    const BrainLabSeating& brains
);

/// Starts the current mission or skirmish again with its original mutators.
///
/// A loaded skirmish keeps the saved map, players and rules even if the room differs.
/// @param[in,out] runtime the run showing the battle
/// @return whether the game can continue
bool restart_battle(Runtime& runtime);

// Defined in runtime_match_menus.cpp.

/// Opens a panel from the mounted installation, preserving the main menu.
bool open_panel(
    Runtime& runtime,
    const char* name,
    Destination next = Destination::pause,
    oa::formats::gui::Widget* prepared = nullptr
);

/// Opens the battle menu. Only an input script's preview uses the play button under the pointer to select a panel.
bool open_pause(Runtime& runtime);

/// Opens the list of games as Play an Opponent does.
/// @return false when the list cannot be drawn
bool open_game_list(Runtime& runtime);

/// Closes the battle's own menu once a box opened from it is left, as the original
/// does: the battle plays on. Without an open menu nothing changes.
void leave_battle_menu(Runtime& runtime);

/// Restores the main menu after Previous or Resume.
void close_panel(Runtime& runtime);

/// Keeps the previous desktop until the player returns from the panel.
void enter_panel(Runtime& runtime);

// Defined in runtime_screen_size.cpp.

/// Returns the shell's frame policy over what this game supplies: the canvas
/// its menus and its battle's interface are drawn on, which the interface
/// places in a larger frame itself, so no battle frame is smaller; and a
/// phone's battle keeps its own size.
///
/// @param canvas the menus' canvas: the main menu's own size, or the size of
///     the battle's interface (ui::hud::reset_hud_size) before a menu is open
/// @param longest_side the longest side of a battle's frame: the largest
///     texture the window's renderer takes, or the largest battle a check
///     may ask for; none where nothing holds it
/// @return the policy
[[nodiscard]] oa::app::FramePolicy kingdoms_frame_policy(
    oa::platform::display_modes::Size canvas, std::optional<int32_t> longest_side
) noexcept;

/// Sets the size the next battle is drawn at, by the frame policy
/// (oa::app::FramePolicy::battle_frame): --resolution's, else the size the
/// window shows, else the stored Screen size, at least the menu's size and
/// scaled down in proportion past the largest texture the window's renderer takes;
/// a phone's battle keeps the size its launch named. A size other than the
/// last, or than the menu's at first, is reported.
///
/// @param runtime the running session, its main menu open
void update_battle_size(Runtime& runtime);

/// Follows the window after its events: the battle's size when the window's
/// changed.
///
/// @param runtime the running session; one without a window changes nothing
void follow_window(Runtime& runtime);

/// Stores a Screen size the player chose for both games, and applies it to
/// the window at once and to the next battle.
///
/// @param runtime the running session
/// @param size the size; desktop_screen_size for Desktop
void take_screen_choice(Runtime& runtime, oa::ui::engine_settings::ScreenSize size);

/// Applies a Screen size to the window at once and to the next battle,
/// without storing it: this game's row of the settings servers
/// (oa::app::SettingsHost::apply_screen_size).
///
/// @param context the running session, a Runtime
/// @param size the size; desktop_screen_size for Desktop
void apply_screen_choice(void* context, oa::ui::engine_settings::ScreenSize size);

/// Lets another renderer draw from the next battle picture on: this game's
/// server of the renderer and hardware acceleration row of the shared apply
/// step (oa::app::EngineServices::apply_render_tier). The battle asks the
/// settings in effect which renderer draws each picture, so only the
/// renderer the window says drew the last one is forgotten.
///
/// @param context the running session, a Runtime
/// @param renderer the renderer chosen
/// @param acceleration the hardware acceleration chosen
void apply_render_tier(
    void* context,
    oa::ui::engine_settings::Renderer renderer,
    oa::ui::engine_settings::HardwareAcceleration acceleration
);

/// Returns the sizes the installed options offer, the same as Settings, and
/// the size they open at: the stored one, or the window's own where that is
/// another.
///
/// @param runtime the running session
/// @return the sizes
options::ScreenSizes offered_sizes(const Runtime& runtime);

/// Returns a size of the window as the Screen size setting keeps one.
///
/// @param size the size, in display units
/// @return the size, each side held to the longest the setting keeps
oa::ui::engine_settings::ScreenSize setting_size(options::Size size);

// Defined in runtime_first_run.cpp.

/// Reads from a start what keeps the welcome tour hidden, but for its own
/// mark in the preferences, which is read when the menu first shows.
///
/// @param launch the start
/// @return the gate's facts
[[nodiscard]] oa::ui::first_run::GateFacts tour_facts(const Launch& launch);

/// Tells whether the welcome tour covers the main menu in the next frames, so
/// that the menu under it is not shown before.
///
/// @param runtime the runtime
/// @return true until the tour has opened
[[nodiscard]] bool tour_opens_soon(const Runtime& runtime);

/// Opens the welcome tour once the main menu has settled, when it is to show.
///
/// @param runtime the runtime
/// @return true when the menu's picture is to be composed again
bool step_tour(Runtime& runtime);

/// Starts the battle a bench plays in the window (--bench with a view that
/// names a map): a skirmish of two seats with everything in sight, and the
/// view's armies in the middle of its map.
///
/// @param[in,out] runtime the run, its menu and window open
/// @return why it could not start; empty when it is on screen
std::string start_live_bench(Runtime& runtime);

/// Places the bench's camera for the battle frame about to be stepped.
///
/// @param[in,out] runtime the run; one without a live bench is left alone
void aim_live_bench(Runtime& runtime);

/// Notes the frame just presented, begins the measured span once the warm-up
/// has played, and at its end prints what it came to and ends the run.
///
/// @param[in,out] runtime the run; one without a live bench is left alone
void note_live_bench(Runtime& runtime);

/// Stores what the player just answered in the tour, and shows it again
/// after Settings' SHOW AGAIN.
///
/// @param runtime the runtime
void take_tour_answer(Runtime& runtime);

/// Tells whether this start's logo waits for the first welcome. A welcome
/// already stored, a start that skips the film, and a run with no player
/// play it at once.
///
/// @param runtime the runtime
/// @return true when the logo follows the welcome
[[nodiscard]] bool opening_waits(const Runtime& runtime);

/// Plays the logo film and notes that it has finished.
///
/// @param runtime the runtime
void play_logo(Runtime& runtime);

// Defined in runtime_installed_options.cpp.

/// Reads this game's own options from the player's profile into the settings
/// in effect, with the hack overrides of the profile played.
/// @param services the run's, which hold the settings in effect
/// @param profile_id the id the hack overrides are stored under (overrides_profile_id); empty
///     before the played profile is known
void share_game_options(
    const oa::ui::game_switch::GameServices& services, std::string_view profile_id
);

/// Writes this game's own options, as Settings chose them, among the
/// player's preferences.
///
/// @param[in,out] values the preferences; other entries stay
/// @param chosen the settings
void write_game_options(
    oa::platform::preferences::Values& values, const oa::ui::engine_settings::EngineSettings& chosen
);

/// Returns the id the player's overrides of the standard hacks are stored under.
///
/// @param runtime the run, its profile resolved
/// @return the played profile's id, an id of its own for a mod folder without a profile, or
///     the plain game's
[[nodiscard]] std::string overrides_profile_id(const Runtime& runtime);

/// Puts the standard hacks in effect: the played profile's, with the player's own changes over
/// them while Developer Mode is on. A running battle follows the hacks of the view. Those that
/// change its rules wait in Runtime::latest_profile for the next battle. A change that does not
/// fit is left out, and the log says why.
///
/// @param[in,out] runtime the run
/// @param settings the settings in effect
void apply_hack_overrides(
    Runtime& runtime, const oa::ui::engine_settings::EngineSettings& settings
);

/// Makes the profile with the player's latest changes the one that is played. Call it as a room
/// or a battle opens, never while one is open, since both keep to the rules they began with.
///
/// @param[in,out] runtime the run
void play_latest_profile(Runtime& runtime);

/// Makes the battle of one machine that is about to load, with the player's latest changes of
/// the standard hacks.
///
/// @param[in,out] runtime the run
/// @param external_saves whether the save and load choosers belong to the shell
/// @return the battle, not loaded yet
[[nodiscard]] std::shared_ptr<LiveBattle>
begin_played_battle(Runtime& runtime, bool external_saves);

/// Makes the battle of an open room that is about to load. It plays by the profile the room was
/// opened with, which its machines agreed on.
///
/// @param[in,out] runtime the run
/// @param external_saves whether the save and load choosers belong to the shell
/// @return the battle, not loaded yet
[[nodiscard]] std::shared_ptr<LiveBattle> begin_room_battle(Runtime& runtime, bool external_saves);

/// Keep the live session and the saved profile on the same sound, mouse and cursor choices.
void set_game_options(
    platform::Options& options, const oa::ui::engine_settings::EngineSettings& chosen
);

/// Returns the preferences as they are now: a profile's, with this game's own
/// options as the run holds them, which it may not have written yet. The run
/// holds the settings both games share only as they were when it started.
///
/// @param runtime the runtime
/// @param file the profile
/// @return the values by their keys
[[nodiscard]] std::map<std::string, std::string>
current_preferences(const Runtime& runtime, const std::filesystem::path& file);

/// Writes this game's own options into the player's profile. The options
/// were read with the whole profile when the game started, so the settings
/// both games share are left as the profile has them now. Settings then shows
/// the options as written.
void save_game_options(const Runtime& runtime);

/// The F2 preview has no active map. Use the player's setup choices until
/// the battle supplies the actual settings and map name.
std::vector<options::Row> preview_settings(const Runtime& runtime);

/// Whether this installation has its own options dialog.
bool has_installed_options(const Runtime& runtime);

/// Plays a sound a screen names, when the session has a sound device.
void play_menu_sound(Runtime& runtime, const std::string& name);

/// The sound files named by the screens open now: the battle with its menu, or the
/// menu, and a saved games chooser over it.
std::vector<std::string> open_sounds(const Runtime& runtime);

/// Makes the player of a box about to open over the screens open now.
/// @param[in,out] runtime the run, which outlives the box
/// @return plays a sound the box names. One whose key closes the box is heard only as
/// `outlasts_box` says.
std::function<void(const std::string& file, bool closing)> box_sound(Runtime& runtime);

/// Shows one of the options screens, heard through the session's device.
void show_options(Runtime& runtime, std::unique_ptr<options::Screen> screen);

/// Opens the installed options dialog on its first page, over the main menu
/// or over a battle's own menu.
void open_installed_options(Runtime& runtime);

/// Opens the game information over the battle on screen, with the battle's own
/// settings and its mission's or its map's text. The battle stands still under
/// it, unless others play in it.
void open_battle_information(Runtime& runtime);

/// The open options dialog's controls where the screen shows them: as
/// installed, and in the middle of a battle larger than the menus.
formats::gui::Widget shown_options(const Runtime& runtime);

/// Darkens a frame and draws the open options dialog over it.
///
/// @return false when a control could not be drawn; the run's problem says why
bool draw_options(Runtime& runtime, Frame& frame);

/// Routes one event to the open options dialog and closes it on OK or Cancel.
bool take_options_dialog(Runtime& runtime, const MenuEvent& event);

// Defined in runtime_save_chooser.cpp.

/// Draw the same dialog over either a battle frame or the pause menu preview.
bool draw_chooser(Runtime& runtime, Frame& frame);

/// Types the letters of a window's text that no key gives in the name of a saved game.
///
/// @param text the window's UTF-8 text
/// @return true when a letter was typed
bool type_save_name(Runtime& runtime, std::string_view text);

/// Keep the paused menu behind the dialog, with the same pointer and no click through.
bool chooser_event(Runtime& runtime, const MenuEvent& event);

/// Opens the saved games for setup, a campaign book, a paused battle or a menu preview.
void open_chooser(Runtime& runtime, std::string_view button);

/// Measures texts for a name's field, in the font of its control.
/// @param runtime the installed pictures, which outlive the result
/// @return the width of a text in pixels
[[nodiscard]] ui::gui::panel::TextMeasure control_text_width(Runtime& runtime);

// Defined in runtime_notices.cpp.

/// Shows the installation's notices: where a discovered folder was found, or
/// a missing expansion.
///
/// @param runtime the running session
/// @param found_from the words for where the shell discovered the folder on
///     this start; empty for a folder it did not discover
void installation_notices(Runtime& runtime, std::string_view found_from);

/// Draws a menu or a room as a box over it leaves it: the help line is empty, and a network room
/// has no button held down and no caret in its line of talk. A battle and its menus stay as they
/// are.
/// @return false when the screen could not be drawn
bool rest_screen(Runtime& runtime);

/// Both the opening preview and a live requester cover the last composed
/// picture, including any panel that was already over the main menu.
bool show_message(Runtime& runtime, const ui::screens_dialogs::Request& request);

/// Takes a message off the screen without an answer when what it covers goes away.
void drop_message(Runtime& runtime);

/// Tells whether the game this run plays has the Iron Plague.
///
/// @param runtime the running session
/// @return true when its files hold the expansion and no option hides it;
///     false before the files are open
[[nodiscard]] bool iron_plague_installed(const Runtime& runtime);

/// Shows the Iron Plague notice once on this main menu when the data is absent.
void maybe_iron_plague_notice(Runtime& runtime);

// Defined in runtime_lifecycle.cpp.

/// The game hooks' create: makes the run's store and opens what the run
/// starts on.
bool create_game(void* context);

/// Writes the run's report on the standard output.
void write_report(const Runtime& runtime);

/// Writes what clicks did since the last frame.
void write_pending(Runtime& runtime);

/// Writes the help line a pack or a change of language replaced, once, after
/// the menu report.
///
/// A run with neither writes nothing, so its report stays as it was.
void note_pack_help(Runtime& runtime);

/// The game hooks' shutdown.
void shutdown_game(void* context);

/// Opens the key layout the launch names for this run and keeps it, once the
/// launch is bound.
///
/// @param[in,out] runtime the run
/// @return why the run cannot use it, each problem on a line of its own;
///     empty when it can, or when the launch names none
[[nodiscard]] std::string open_run_keys(Runtime& runtime);

/// Writes a problem to the error stream, ending it with a new line.
void write_problem(const std::string& problem);

// Defined in runtime_endgame.cpp.

/// Keeps the match owner alive through scoring and the next screen selection.
void begin_finish(Runtime& runtime, const MatchFinish& finish);

/// Ends the running battle on its last picture and opens its statistics.
///
/// A network battle leaves its session first, so nobody waits for this machine
/// while the player reads. A battle the War Room launched also hands its scores
/// to the extension here, and its statistics lead back to the War Room.
/// @param[in,out] runtime the run, whose battle stays loaded under the statistics
void finish_battle(Runtime& runtime);

/// The input file supplies the standings. Draw the installed map once
/// for runs without a running match's last frame.
void resume_finish(Runtime& runtime, const SkirmishFinish& position);

// Defined in runtime_recordings.cpp.

/// Tells whether to record the next game.
/// @param runtime the run whose preferences and command line decide
/// @return true when the game should be kept
bool records_games(const Runtime& runtime);

/// Chooses the next recording's file, taking any explicit file name.
/// @param[in,out] runtime the run starting a battle
/// @param map the map the players chose
/// @param asked name requested in room chat, empty for the date and map
/// @return the file to write
std::filesystem::path
next_recording(Runtime& runtime, std::string_view map, std::string_view asked);

/// Tells the player whether the battle is being recorded.
/// @param[in,out] runtime the run starting a battle
/// @param file where the game is being recorded
/// @param problem why the recording could not start, empty on success
/// @return the same line for the battle's message list
std::string
recording_notice(Runtime& runtime, const std::filesystem::path& file, const std::string& problem);

/// Tells the player, once and in the battle's message list, when the disk has refused
/// the recording of the battle being played, or the last write of the battle before it.
/// @param[in,out] runtime the run showing the battle
void follow_recording(Runtime& runtime);

/// Finishes a skirmish's recording as its battle is taken down.
/// @param[in,out] runtime the run, with its battle still there or without one
void end_recording(Runtime& runtime);

/// Leaves the network room and lets it go.
/// @param[in,out] runtime the run, with a room or without one
void end_room(Runtime& runtime);

/// Keeps why a finished recording is not whole, unless its battle has told the player.
/// The next battle's message list or a box over the menu tells it.
/// @param[in,out] runtime the run whose battle has ended
/// @param problem why it is not, empty when it is
void keep_lost_recording(Runtime& runtime, const std::string& problem);

/// Shows what `keep_lost_recording` kept in a box over the menu, when no battle is there.
/// @param[in,out] runtime the run
void show_lost_recording(Runtime& runtime);

/// Readies one recording for watching. The battle is always the recorded map's.
/// @param runtime the run whose battle will show the recording
/// @param path recording to watch
/// @param[out] ready the recording, for start_watch
/// @return why the recording cannot be watched, empty when it is readied
std::string ready_watch(
    const Runtime& runtime,
    const std::filesystem::path& path,
    std::unique_ptr<oa::kingdoms::session::demo::Watch>& ready
);

/// Opens the battle that plays the readied recording.
/// @param[in,out] runtime the run, which keeps the recording while its battle is open
/// @param watch the recording
/// @param from the tick it is shown from; nothing shows it from its start
/// @param frames moments already kept for this recording; a new reel when empty
/// @param image one kept moment to load before the first picture; nothing starts at the beginning
/// @return why the battle could not start, empty when it is on screen
std::string start_watch(
    Runtime& runtime,
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch,
    std::optional<uint32_t> from = {},
    std::shared_ptr<RecordingKeyframes> frames = {},
    const std::vector<uint8_t>* image = nullptr
);

/// The battle's kept moments, or a new reel when this watch has none yet.
std::shared_ptr<RecordingKeyframes> armed_keyframes(std::shared_ptr<RecordingKeyframes> frames);

/// Reads one kept moment into the battle, so the next load continues from it.
/// @return false when the moment holds no units
bool open_keyframe_image(LiveBattle& battle, std::span<const uint8_t> image);

/// Plays a headless recording through its jumps, continuing from a kept moment.
/// @return why it could not, empty when the ticks finished
std::string play_demo_jumps(Runtime& runtime);

/// Loads a recorded battle through the same start a straight playback uses.
/// @param report the lines the start writes; a seek appends them, a straight run replaces them
/// @param battle the battle to keep, or null for a straight run that does not keep one
/// @param ticks ticks to simulate, or zero to load and stop
/// @return why the battle could not start, empty when it did
std::string open_recorded_match(
    Runtime& runtime, std::string& report, LiveBattle* battle, std::optional<std::size_t> ticks
);

/// Says how the Library's Export makes files of this game's recordings.
/// @return the functions, which run on the export's worker, and the files' one ending
oa::ui::replay_shelf::ExportMaker recording_export();

/// Fills what the Library lists of a recording or a relay log. It reads the
/// file alone, so it may run on the thread that reads the folder.
/// @param context unused
/// @param file the recording
/// @param[in,out] replay the row, whose path, size and times are set
/// @return false when the file is neither
bool fill_kingdoms_recording(
    void* context, const std::filesystem::path& file, oa::data::replays::Replay& replay
);

/// Starts a recording chosen in the Library. A relay log is made into a
/// recording first.
/// @param[in,out] runtime the run, whose menus wait under the battle
/// @param path the recording or relay log
/// @param from the tick it is shown from; nothing shows it from its start
/// @param[out] past_limit how large the recording is when it is refused for that
/// @return why the recording could not be played, empty when its battle is open
std::string watch_recording(
    Runtime& runtime,
    const std::filesystem::path& path,
    std::optional<uint32_t> from,
    oa::kingdoms::session::recording::PastLimit& past_limit
);

/// Opens the Library at Replays over the connection screen.
/// @param context the run, as the session's owner
void open_recordings_library(void* context);

/// Leaves the recording. The Library returns at Replays when it started the
/// battle, over the screen it was on, and the main menu otherwise.
/// @param[in,out] runtime the run whose battle plays the recording
/// @param problem why the recording stopped by itself, for its row to say
bool stop_watching(Runtime& runtime, std::string problem = {});

/// Draws the playback menu over the frozen battle and routes its buttons.
bool open_playback_menu(Runtime& runtime);

// Defined in runtime_netgame.cpp.

/// Makes a room that reports to the standard output. Its frames are written there only in a run
/// nobody watches, where a check reads them: they hold everything the players say.
/// @param runtime the run
/// @param hosting true for the machine advertising the game
/// @return the new room, not connected yet
[[nodiscard]] std::unique_ptr<LanRoom> new_room(const Runtime& runtime, bool hosting);

/// Names the battle room's panel: a battle the War Room launched meets in
/// the online room, every other network game in the plain one.
///
/// @param runtime the run
/// @return the panel's file name without its folder
const char* room_panel(const Runtime& runtime);

/// Opens the battle room's panel, or opens it again after a choice in the
/// room. The online room comes from the lobby, with the line the player is
/// typing kept in its chat field.
///
/// @param[in,out] runtime the run
/// @return false when the panel cannot be opened; an installation without the
///         online room ends the launch and shows the War Room instead
bool open_room(Runtime& runtime);

/// Opens the game list under the address dialog.
///
/// @param[in,out] runtime the run
/// @return false when the panel cannot be opened
bool close_room_dialog(Runtime& runtime);

/// Opens the connection screens over the network menu, with the names the player
/// gave before. An installation without them keeps the menu and says so.
///
/// @param[in,out] runtime the run, with the `selectgame` panel open
void open_connection_screens(Runtime& runtime);

/// Drops what a battle room left on screen, so the next one starts with an
/// empty chat list and draws its own rows.
///
/// @param[in,out] runtime the run
void forget_room(Runtime& runtime);

/// Puts text the window took from the keyboard in the room's chat line.
///
/// @param[in,out] runtime the run
/// @param text the characters, as the player's keyboard layout gives them
/// @return whether the line changed; false when no room is on screen
bool type_room_line(Runtime& runtime, std::string_view text);

/// Gives seats read from a launched battle as the War Room takes them.
///
/// @param scores the seats; the result names their game id
WarRoomLaunchEnd launch_scores(const Runtime::WarRoomScoreHandoff& scores);

/// Hands the War Room the scores of the launched battle on screen when they are due.
///
/// @param[in,out] runtime the run
void report_running_scores(Runtime& runtime);

/// Ends a battle the War Room launched, wherever it stands: the search for
/// its host, its open room or the battle itself. Every way out of a launch
/// comes through here, so none leaves a room or a route behind.
///
/// @param[in,out] runtime the run
/// @param scores seats read before the battle was released; null sends none
/// @return what the launch's route reports as it is removed
WarRoomLaunchEnd end_launch(Runtime& runtime, const Runtime::WarRoomScoreHandoff* scores = nullptr);

/// Closes a launched battle's network game, and hands its scores to the extension.
///
/// The player still has to leave the battle: the scores may be on the screen.
///
/// @param[in,out] runtime the run, whose room is released
/// @param scores the seats to report, or null when the battle has none
/// @return what the launch's route reports as it is removed
WarRoomLaunchEnd close_launch(Runtime& runtime, const Runtime::WarRoomScoreHandoff* scores);

/// Leaves the War Room and any battle it launched.
///
/// @param[in,out] runtime the run
void leave_online(Runtime& runtime);

/// Shows the War Room again after a launched battle or its room.
///
/// @param[in,out] runtime the run
void show_war_room(Runtime& runtime);

/// Report failed connections in the browser, or in the War Room for a battle
/// it launched. Automated starts also fail the run.
bool connection_error(Runtime& runtime, std::string problem);

/// Takes the line typed in the battle room. `.record` stays on this machine.
/// The online room's chat list shows the player's own line too.
bool take_room_line(Runtime& runtime);

/// Keeps the same connection from Update through Join, and while waiting for a guest.
bool connect_room(
    Runtime& runtime,
    MenuAction action,
    std::string_view address = {},
    const multiplayer::HostedGame* hosted = nullptr
);

/// Drives a battle the War Room launched: takes the launch the extension
/// hands over, opens its room at the launch's address on the interface
/// this run binds, and looks for the host when this machine joins. The
/// players make ready and start in the room themselves; only a scripted
/// match is taken to the start. The battle itself is left playing; leaving
/// it ends the launch in return_from_battle. A battle whose fixed tick
/// count ran inside the room's start leaves the same way once no live
/// battle is showing.
///
/// @param[in,out] runtime the run
/// @return true when the frame changed
bool drive_war_room_launch(Runtime& runtime);

/// Applies a click on the name in a row of the open network room: an empty row
/// seats a computer player, and a computer player of this machine leaves its row.
/// A host who clicks another player is asked whether to put them out.
///
/// @param[in,out] runtime the run, with its room open
/// @param row the row, from 0
/// @return true when the frame changed
bool click_room_name(Runtime& runtime, uint8_t row);

/// Applies the answer to that question, once its message is gone.
///
/// @param[in,out] runtime the run, with its room open
/// @param player the session id of the player the host was asked about
/// @param choice the answer: 1 for OK, which puts the player out
/// @return true when the frame changed
bool answer_rejection(Runtime& runtime, uint32_t player, int32_t choice);

/// A scripted match spends no frame budget while waiting for the other process.
bool poll_room(Runtime& runtime);

/// Points the match loop at the War Room session for one scripted battle.
///
/// @param war_room the run's War Room, which outlives the battle
void arm_live_war_room_pump(const WarRoomHooks& war_room);

/// Forgets the session arm_live_war_room_pump named.
void disarm_live_war_room_pump();

/// Services an armed live session, at most ten times a second.
void pump_live_war_room_during_match();

/// Returns the rows of a list a turn of the wheel passes, positive toward its end.
///
/// @param event the turn
[[nodiscard]] int wheel_rows(const MenuEvent& event);

/// Shows the chat lines the other players have sent to the online room, and who is in the
/// gathering of a War Room battle.
///
/// @param[in,out] runtime the run
/// @return true when a line arrived or the people changed
bool take_room_chat(Runtime& runtime);

/// Leaves an open battle room by its Previous button or Escape: to the War
/// Room when the War Room launched it, otherwise to the main menu.
///
/// @param[in,out] runtime the run
void leave_panel(Runtime& runtime);

/// Gives the War Room's screens an event that only they take: the secondary
/// button, the wheel or typed text.
/// @return true when the screen is to be drawn again
bool take_war_room_input(Runtime& runtime, const MenuEvent& event);

// Defined in runtime_play_host.cpp.

/// Gives the battle the menu pointer's place.
void take_menu_pointer(Runtime& runtime);

/// Takes what the player did while a battle loaded. The keys go to the battle once it has made its
/// first step. A press of a mouse button, a finger or a gamepad button other than Start is lost
/// with the loading screen.
///
/// @param[in,out] runtime the run, whose battle has loaded; without a window nothing waits
void take_loading_input(Runtime& runtime);

/// Keep the loaded match and its input coordinates until the player leaves the field.
void enter_battle(Runtime& runtime, std::shared_ptr<LiveBattle> battle);

/// Ends the battle's match, and closes the map pack and the mutators it was played with.
///
/// Every way out of a battle ends here. Windows does not let the Library update or remove a
/// package while one of its archives is open.
///
/// @param[in,out] runtime the run, whose battle may have gone already
void drop_battle(Runtime& runtime);

/// Makes the speed the battle has now the player's Game Speed, with which the next battle
/// starts. It is saved with the next options that are. A recording's speed is not kept.
///
/// @param[in,out] runtime the run, whose battle has loaded
void keep_battle_speed(Runtime& runtime);

/// Release the battle before its room, which owns the active match records.
void release_battle(Runtime& runtime);

/// Reads the scores a launched battle reports, before the battle is released.
///
/// @param runtime the run
/// @return the seats, or nothing when the War Room launched no battle
[[nodiscard]] std::optional<Runtime::WarRoomScoreHandoff>
read_launch_scores(const Runtime& runtime);

/// Shows the War Room again after a launched battle that was played.
///
/// @param[in,out] runtime the run
void return_to_war_room(Runtime& runtime);

/// Return to the connection screen, setup or the chapter book. A battle
/// the War Room launched returns to the War Room instead: its room is
/// released and the extension removes the launch's route, here, for a player
/// who leaves the battle, a lost connection and a scripted match. A battle
/// played to its end shows its scores first (finish_battle).
bool return_from_battle(Runtime& runtime);

// Defined in runtime_touch.cpp.

/// Rewrites an event into an installed key. True when the overlay keeps it.
bool issue_command(Runtime& runtime, MenuEvent& event, const char* command);

/// Shows the touch or pad overlay and rewrites a hit into the battle's input.
/// @return true when the overlay consumed the event
bool route_battle_touch(Runtime& runtime, MenuEvent& event);

/// Lays the touch and pad overlay out over the battle as it was just drawn: a selection may have
/// brought the build buttons up, or taken them away, with no event since.
/// @param[in,out] runtime the run, in a battle whose overlay shows
void lay_out_battle_touch(Runtime& runtime);

/// Does what the overlay has come due with no event: a held button's help, a held group, and the
/// map's motion after two fingers let it go. Call it once a frame, before the battle's step.
///
/// @param[in,out] runtime the run, in a battle
void step_battle_touch(Runtime& runtime);

/// Opens the order wheel when a held mouse button has waited long enough.
/// Call it once a frame, after the battle's keys have moved the clock.
///
/// @param[in,out] runtime the run, in a battle
void step_order_wheel(Runtime& runtime);

/// @param runtime the run
/// @return true while the order wheel holds a ring open over the battle
[[nodiscard]] bool order_wheel_shown(const Runtime& runtime);

// Defined in runtime_pad.cpp.

/// The panels of the screen that takes input now, outside play.
struct ShownPanels {
    std::vector<formats::gui::Widget> panels{}; ///< back to front, with their controls
    bool over{};   ///< a box over the screen, which hides the menu's own buttons
    bool dialog{}; ///< the panel is a dialog of the screen, not the screen itself
};

/// Returns the panels of the screen that takes input now. While a battle
/// plays with nothing of the menus over it, they are those behind it.
///
/// @param runtime the running session
/// @return the panels
[[nodiscard]] ShownPanels shown_panels(const Runtime& runtime);

/// Tells whether a point is on a button, a box to tick or an arrow of the screen
/// that takes input now, or on one of Open Annihilation's own buttons there.
///
/// @param runtime the running session
/// @param x the point's column on the menu
/// @param y the point's row on the menu
/// @return false on a row, a track, a text field and empty ground
[[nodiscard]] bool button_at(Runtime& runtime, int32_t x, int32_t y);

/// Takes a gamepad button on a menu, as on Total Annihilation's 640x480
/// menus: the D-pad and the bumpers move the focus, which brings the pointer
/// to the control as a mouse would, A clicks the focused control (with none,
/// it focuses the first), B is Escape and Start is Enter. A list takes up and
/// down on its rows and a slider left and right on its steps, as the
/// keyboard's arrows do.
///
/// @return what the menu did, or none for a button or a screen left to the
///     existing handling (the battle, the open Open Annihilation dialogs)
std::optional<bool> take_pad_menu(Runtime& runtime, const MenuEvent& event);

/// Copies the Controller rows, and the key repeat, onto the run. The menus and the battle HUD
/// read them from there.
///
/// @param[in,out] runtime the run
/// @param chosen the settings in effect
void apply_pad_settings(Runtime& runtime, const oa::ui::engine_settings::EngineSettings& chosen);

/// What one poll of the pad did to the menu.
struct PadMenusStep {
    bool changed{}; ///< a control, a click, a wheel or the pointer moved
    bool stop{};    ///< the cinema quit, or a problem: the frame returns false
};

/// Steps the menus' stick, trackpad pointer, stick cursor, gyro and held directions once.
/// A check sets Runtime::pad_sample and Runtime::pad_sample_set; otherwise an open pad is read.
/// Nothing is moved while a battle has the screen and no chooser or options dialog does.
/// On an Open Annihilation page the stick, a held direction, the wheel and the trackpad
/// go where the D-pad's buttons already go.
///
/// @param[in,out] runtime the run
/// @return whether the menu changed, and whether the frame stops
PadMenusStep advance_pad_menus(Runtime& runtime);

/// Takes the keys that choose and press a battle room's controls.
///
/// Tab moves the pad's focus to the room's next control and Shift with Tab to
/// the one before, through the layer's buttons after the room's own. Enter
/// presses a layer's button that has the focus. A pointer press on the room's
/// own controls takes the focus from a layer's button.
///
/// In the network room Enter and Space press any button or box that has the
/// focus, and a pointer press gives the focus to the control under it. A line
/// begun in the chat takes the focus away and has every key but Tab.
///
/// @param[in,out] runtime the running session
/// @param event the event
/// @return what the room did, or none for a key left to the room
std::optional<bool> take_setup_button_key(Runtime& runtime, const MenuEvent& event);

// Defined in runtime_language.cpp.

/// Returns the language the sound device loads its voices in, as Settings'
/// Speech row reads it. It changes when the player accepts a language, not
/// while the list is open.
const char* installation_speech();

/// Removes the hook the Boneyards' screens ask for a pack's words through, when it is Kingdoms'.
void forget_language_hooks();

/// Shows the menu's words in the language the player chose. Open menus are
/// built again, since their captions were looked up when they opened.
void change_interface_language(Runtime& runtime, const std::string& choice);

/// Shows the menus, the battle and the voices in the language the options
/// name now, as after Settings' Cancel has put the options back.
void follow_interface_language(Runtime& runtime);

/// Shows the shared words in the command line's language, when it names one.
/// The shell knows only the stored language, and shows them in that at the
/// start and when it accepts another one.
void show_command_language(const Runtime& runtime);

/// Shows the language chosen: this game's server of the language row of the
/// shared apply step (oa::app::EngineServices::set_language_choice). A
/// choice that is the one stored changes nothing. With none stored, the
/// default the settings show changes nothing either, so the apply step may
/// name the language with every change: the language the game's own
/// preferences or the installation gave stays, and nothing is stored.
///
/// @param context the running session, a Runtime
/// @param choice "system" or a tag
void set_language_choice(void* context, std::string_view choice);

// Defined in runtime_map_side_check.cpp.

/// Writes a map past 1280 cells into the mod folder and asks the map picker.
///
/// Called from create_game when `--check-map-side` was given. The line is
/// reported once and the menu is not opened.
bool run_map_side_check(Runtime& runtime);

// Defined in runtime_fark.cpp.

/// Says why a run cannot have the automation endpoint it asks for.
///
/// @param headless the run opens no window and runs no main loop to serve from
/// @return the reason; empty when the run asks for none or can have it
[[nodiscard]] std::string endpoint_refusal(bool headless);

/// Opens the automation endpoint when the command line asked for it, once
/// the run has its window and knows its preferences file. A film the run
/// plays serves it too.
///
/// Throws std::runtime_error when it cannot be opened.
///
/// @param[in,out] runtime the running session
void open_endpoint(Runtime& runtime);

/// Serves the automation endpoint at one stage of a frame, once it is open.
///
/// @param[in,out] runtime the running session
/// @param stage the stage
void serve_endpoint(Runtime& runtime, oa::app::FrameStage stage);

/// The format this machine names computer players from (setup.ai-player-name-format).
/// @param runtime the running game
/// @return the played profile's format, or empty for the installed names
[[nodiscard]] std::string computer_name_format(const Runtime& runtime);

} // namespace runtime_calls

using namespace runtime_calls;

} // namespace oa::kingdoms::app
