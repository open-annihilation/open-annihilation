// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Brain Lab asks of the game it runs in. The lab's screens, its panels,
// its editor, its reloads and its replays are one implementation
// (brain_lab_desk.hpp); each game answers these questions about its match,
// its seats, its units, its brains and its map, and carries out what the lab
// asks for.
#pragma once

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/inspector.hpp"
#include "oa/app/brain_lab/setup.hpp"
#include "oa/app/brain_lab/streams.hpp"
#include "oa/app/brain_package.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {
class OaLayer;
} // namespace oa::ui::oa_layer

namespace oa::app {

/// The reasons a seat's orders are refused by, in the order
/// BrainLabSeatReading::refused holds them. They are the tally's own names,
/// as brain.order_counts gives them: code, not words.
inline constexpr std::array<std::string_view, 6> brain_lab_refusals{
    "not_own", "dead", "not_seen", "not_buildable", "over_limit", "by_engine"
};

/// One seat as the game's records hold it at the end of a tick.
struct BrainLabSeatReading {
    /// What the seat has stored of each resource, in the order of
    /// BrainLabGame::resources.
    std::array<int64_t, brain_lab_resources> stored{};
    uint32_t units{};        ///< its units, those being built included
    int64_t army{};          ///< the cost of its finished units that move
    uint64_t instructions{}; ///< every instruction its brain has run
    /// Its brain's sandbox; null for the built-in player and a stopped brain.
    const oa::data::script_host::Sandbox* sandbox{};
    /// Its orders refused over the match, by brain_lab_refusals.
    std::array<uint64_t, brain_lab_refusals.size()> refused{};
};

/// How a seat is named and coloured.
struct BrainLabSeatFace {
    std::string name{};              ///< the brain's name, or its id
    std::array<uint8_t, 3> colour{}; ///< the seat's colour in the match
};

/// The game's speed, in steps from normal.
struct BrainLabSpeed {
    int32_t now{};    ///< the speed the match runs at
    int32_t wanted{}; ///< the speed asked for, which `now` moves towards
};

/// What seating a reload's code came to.
struct BrainLabReseated {
    /// What the running code's `save` came to.
    oa::sim::brains::SaveOutcome saved{oa::sim::brains::SaveOutcome::absent};
    std::size_t saved_bytes{}; ///< the bytes the new code's `start` received
    std::string failure{};     ///< why the new code did not take the seat; empty when it did
    /// The script error behind the failure; its kind is none for a refusal.
    oa::data::script_host::ScriptError error{};
    bool playing{}; ///< a brain, old or new, plays the seat now
};

/// A map as the setup screen shows it.
struct BrainLabMap {
    std::string title{};    ///< the name players see
    std::string size{};     ///< its width and height, as its settings or its pack write them
    int32_t players{};      ///< the most players it takes; 0 when not known
    int32_t squares_wide{}; ///< its width in map squares; 0 when not known
    int32_t squares_high{}; ///< its height in map squares; 0 when not known
    /// Its start positions for each count of seats, by the count; an empty
    /// value where the map's settings could not be read.
    std::array<std::optional<std::vector<brain_lab_setup::Start>>, brain_lab_most_seats + 1>
        starts{};
    /// Its picture, brain_lab_preview_pixels square, four bytes a pixel;
    /// empty for none.
    std::vector<uint8_t> picture{};
};

/// The side of a setup map's picture in pixels: a terrain file's minimap is
/// at most 252 on a side, so this keeps every pixel of it.
inline constexpr int32_t brain_lab_preview_pixels = 256;

/// A brain as the setup screen's seat row names it.
struct BrainLabBrainName {
    std::string name{};  ///< the brain's name
    std::string level{}; ///< the level's name
};

/// What does not change while a game runs.
struct BrainLabGame {
    /// The words of the game's resources in English, in the order a reading
    /// stores them; an empty word leaves the column and the graph out.
    std::array<std::string_view, brain_lab_resources> resources{};
    std::size_t most_seats{brain_lab_most_seats}; ///< the most seats a match takes
    /// The built-in player has Easy, Medium and Hard.
    bool built_in_levels{true};
    /// The teams a seat may join, numbered 1 to this; at most brain_lab_team_count.
    uint8_t teams{brain_lab_team_count};
};

/// Where the drawing hooks place a point on the screen.
struct BrainLabScreenPoint {
    int32_t x{}; ///< column, in the picture's pixels
    int32_t y{}; ///< row, in the picture's pixels
};

/// A unit a drawn mark rings.
struct BrainLabMarked {
    int32_t x{};      ///< how far east it stands, in world units
    int32_t z{};      ///< how far south it stands, in world units
    int32_t radius{}; ///< half its footprint's longer side, in world units; 0 for none
};

/// How a frame takes what the brains draw over the battlefield. The hooks
/// last for the one drawing.
struct BrainLabCanvas {
    void* context{};      ///< passed back to every hook
    int32_t thickness{1}; ///< the pixels a line is thick
    /// Returns where the frame shows a point of the ground, given how far
    /// east and south it is as 16.16 world units. Never null.
    BrainLabScreenPoint (*place)(void* context, int32_t x, int32_t z){};
    /// Draws a one pixel line in a colour. Never null.
    void (*line)(
        void* context,
        BrainLabScreenPoint from,
        BrainLabScreenPoint to,
        const std::array<uint8_t, 3>& colour
    ){};
    /// Returns a text's width and height at the frame's text size, both 0
    /// without a font. Null draws no text.
    std::array<int32_t, 2> (*measure)(void* context, std::string_view text){};
    /// Draws a text with its top left at a point. Null draws no text.
    void (*text)(
        void* context,
        int32_t left,
        int32_t top,
        std::string_view text,
        const std::array<uint8_t, 3>& colour
    ){};
};

/// What Brain Lab asks of the game. Every hook is given `context` first. A
/// hook that may be null says what null means; the others are always set.
struct BrainLabHooks {
    void* context{};     ///< passed back to every hook
    BrainLabGame game{}; ///< what does not change while the game runs

    // -- The match on screen -------------------------------------------------

    /// Tells whether a match is loaded.
    bool (*loaded)(void* context){};
    /// Tells whether the run has a window; without one the lab keeps no
    /// streams and opens no panels.
    bool (*windowed)(void* context){};
    /// Returns the match's tick.
    uint32_t (*tick)(void* context){};
    /// Returns the seed the match was started with.
    uint32_t (*seed)(void* context){};
    /// Returns the match's speed.
    BrainLabSpeed (*speed)(void* context){};
    /// Tells whether the game's own pause holds the match.
    bool (*paused)(void* context){};
    /// Takes the game's own pause, or lets it go.
    void (*pause)(void* context, bool paused){};
    /// Tells whether the game's menu holds the match, and the battlefield is
    /// its own.
    bool (*menu_open)(void* context){};
    /// Tells whether something else, such as photo mode, has the battlefield
    /// to itself.
    bool (*covered)(void* context){};
    /// Tells whether the match's end has been shown.
    bool (*finished)(void* context){};
    /// Tells whether the game's own rules have decided the match.
    bool (*decided)(void* context){};
    /// Tells whether a failed tick keeps the match from running on.
    bool (*blocked)(void* context){};
    /// Plays ticks while the match is paused, one after another, and draws
    /// the frame from where they left it. After each it asks
    /// BrainLabDesk::take_stop, and stops there when that says so.
    ///
    /// The ticks to play at most are given, and the real time they may take:
    /// 0 for no limit. Returns the ticks played.
    uint32_t (*play)(void* context, uint32_t ticks, std::chrono::milliseconds budget){};
    /// Lets go of anything the player has selected. Null for a game that
    /// selects nothing in a match nobody plays.
    void (*clear_selection)(void* context){};

    // -- Starting and ending -------------------------------------------------

    /// Tells whether the main menu shows with nothing over it.
    bool (*menu_free)(void* context){};
    /// Tells whether the main menu shows, whatever is over it, and no match
    /// is loaded: the setup screen's place.
    bool (*menu_shown)(void* context){};
    /// Starts a setup's match from the main menu. Returns why it did not
    /// start; empty when it did.
    std::string (*start)(void* context, const BrainLabSetup& setup){};
    /// Leaves the match on screen and starts a setup's match again. A replay
    /// plays the code BrainLabState::started_packages holds, and leaves the
    /// view where it was. Returns why it did not start; empty when it did.
    std::string (*start_again)(void* context, const BrainLabSetup& setup, bool replay){};
    /// Goes to the main menu and tells the player why a match did not start.
    void (*refuse)(void* context, std::string_view reason){};
    /// Ends the match on screen, which the lab's end rule has decided.
    void (*end)(void* context){};

    // -- Seats ---------------------------------------------------------------

    /// Returns how a seat is named and coloured.
    BrainLabSeatFace (*face)(void* context, uint8_t seat){};
    /// Reads every seat of the match: one entry a seat, in seat order.
    void (*read_seats)(void* context, std::span<BrainLabSeatReading> seats){};
    /// Returns what a seat's brain owes for turns past its budget.
    oa::sim::brains::SeatDebt (*debt)(void* context, uint8_t seat){};
    /// Posts a line among the match's messages.
    void (*post)(void* context, const std::string& text){};
    /// Returns the seat whose view shows, or -1 for the whole map.
    int32_t (*viewed)(void* context){};
    /// Shows a seat's view and sight, moving the camera to the seat's units
    /// when none is in view; -1 shows the whole map.
    void (*view)(void* context, int32_t seat){};

    // -- Units ---------------------------------------------------------------

    /// Tells whether a unit stands in a slot.
    bool (*unit_there)(void* context, uint16_t slot){};
    /// Reads a unit for the inspector. False when its slot holds no live
    /// unit, or one of another type than `type`, which is 0 for any.
    bool (*read_unit)(void* context, uint16_t slot, uint16_t type, BrainLabUnit& unit){};
    /// Returns the unit name of the type of the unit in a slot, such as
    /// ARMCOM; empty for an empty slot.
    std::string (*unit_type)(void* context, uint16_t slot){};
    /// Returns a type's unit name by its index; empty for no such type.
    std::string (*type_name)(void* context, uint16_t type){};
    /// Finds the unit a mark rings. False when the slot no longer holds the
    /// unit of that generation.
    bool (*marked)(void* context, uint16_t slot, uint32_t generation, BrainLabMarked& unit){};

    // -- Brains --------------------------------------------------------------

    /// Returns the folder that holds one folder per installed brain.
    std::filesystem::path (*brains_folder)(void* context){};
    /// Reads a brain's folder by the game's rules; `error` says why not.
    std::optional<InstalledBrain> (*read_brain)(
        void* context, const std::filesystem::path& folder, std::string& error
    ){};
    /// Applies a seat's level and options to a brain; `error` says why not.
    bool (*resolve)(
        void* context,
        const InstalledBrain& installed,
        const BrainLabSeat& seat,
        ResolvedSeat& resolved,
        std::string& error
    ){};
    /// Returns the package a seat started the match with, as it was read;
    /// null for the built-in player.
    std::shared_ptr<const InstalledBrain> (*package)(void* context, uint8_t seat){};
    /// Returns the files a Workbench copy of an installed brain is made
    /// from in place of its folder's; nothing for the folder's own. Null for
    /// a game that always copies the folder.
    std::optional<std::vector<std::pair<std::string, std::vector<uint8_t>>>> (*copy_files)(
        void* context, std::string_view id
    ){};
    /// Tells whether a brain's folder is a Workbench copy that keeps the
    /// calls of the installed brain it was made from. Null for a game whose
    /// brains all have the same calls.
    bool (*classic_copy)(void* context, const std::filesystem::path& folder){};
    /// Reloads a seat between two ticks: saves what the running code keeps,
    /// closes it, and seats the new code with it.
    BrainLabReseated (*reseat)(
        void* context,
        uint8_t seat,
        const InstalledBrain& installed,
        const ResolvedSeat& resolved,
        bool classic_calls
    ){};
    /// Told of a reload whose old code was closed, once the lab has
    /// reported it: the game keeps the seat's name, log and stop by it.
    /// Null for a game that keeps none of them.
    void (*reseated)(
        void* context,
        uint8_t seat,
        const InstalledBrain& installed,
        const ResolvedSeat& resolved,
        const BrainLabReseated& outcome
    ){};

    // -- The setup screen ----------------------------------------------------

    /// Returns the map a first setup plays; empty when none is installed.
    std::string (*first_map)(void* context){};
    /// Reads a map for the setup screen.
    BrainLabMap (*read_map)(void* context, const std::string& map){};
    /// Tells whether each seat is dealt its start position at random.
    bool (*random_starts)(void* context){};
    /// Returns the names of the sides a seat may play, in side order.
    std::vector<std::string> (*sides)(void* context){};
    /// Returns the colour a seat of a match not yet started will have;
    /// nothing when it cannot be told.
    std::optional<oa::ui::kit::Colour> (*seat_colour)(void* context, std::size_t seat){};
    /// Returns the name of an installed brain and of its level, the first
    /// one for an empty level; nothing when the brain is not installed.
    std::optional<BrainLabBrainName> (*brain_name)(
        void* context, std::string_view id, std::string_view level
    ){};
    /// Opens the brain picker over the setup screen.
    void (*pick_brain)(void* context, BrainPickerRequest request){};
    /// Opens the map browser over the setup screen with a map marked. It
    /// hands its choice to BrainLabDesk::choose_map.
    void (*browse_maps)(void* context, const std::string& map){};

    // -- The game's shell ----------------------------------------------------

    /// Returns the layer the lab's screens are on.
    oa::ui::oa_layer::OaLayer& (*layer)(void* context){};
    /// Returns a stored preference; empty when it is not stored.
    std::string (*preference)(void* context, std::string_view key){};
    /// Stores a preference; an empty value takes it away.
    void (*keep_preference)(void* context, std::string_view key, const std::string& value){};
    /// Tells whether a key is bound to an action in the match.
    bool (*key_means)(
        void* context, std::string_view action, uint32_t sdl_key, uint16_t modifiers
    ){};
    /// Tells whether the last key fired an action.
    bool (*key_fired)(void* context, std::string_view action){};
};

} // namespace oa::app
