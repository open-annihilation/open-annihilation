// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first-run setup: whether it shows, and the steps a player walks.
// A player who already has the game walks the welcome (language, online
// features, the OA buttons). A player who does not walks the setup: language,
// the games, copying, then those two. Installing one more game later walks
// its game step and copying alone. Each game shows the welcome over its own
// main menu. The host fills the model and applies what the player asks. This
// module reads no preference, clock or network.

#pragma once

#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/library/library.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::first_run {

/// The preference that records a finished setup. Absent, or any other word, means it
/// has not been finished.
inline constexpr std::string_view preference_key = "open-annihilation.first-run";

/// The preference that records a welcome finished in Kingdoms. The welcome asks for
/// Open Annihilation as a whole, so either game's answer counts in both (welcome_done).
inline constexpr std::string_view kingdoms_preference_key = "open-annihilation.kingdoms.first-run";

/// The value a finished setup writes. Show again erases the key.
inline constexpr std::string_view preference_done = "done";

/// Tells whether the player has finished the welcome, in whichever game showed it.
///
/// @param values the stored preferences
/// @return true when either game recorded it as finished
[[nodiscard]] bool welcome_done(const std::map<std::string, std::string>& values);

/// Forgets a finished welcome, whichever game recorded it, for SHOW AGAIN.
///
/// @param[in,out] values the stored preferences
void forget_welcome(std::map<std::string, std::string>& values);

/// Why the setup stays hidden, or that it shows.
enum class Hold : uint8_t {
    show,             ///< the setup shows
    done,             ///< the preference is done
    headless_check,   ///< a headless check
    preferences_file, ///< the run named a preferences file
    benchmark,        ///< a benchmark
    stage,            ///< a stage run
    fark,             ///< a FARK run
    unattended,       ///< nobody is watching
};

/// The facts the gate reads. The host fills them from the command line and the preference.
struct GateFacts {
    bool force{};            ///< --first-run
    bool done{};             ///< the preference is done
    bool headless_check{};   ///< a headless check
    bool preferences_file{}; ///< --preferences-file
    bool benchmark{};        ///< a benchmark
    bool stage{};            ///< a stage file
    bool fark{};             ///< --fark
    bool unattended{};       ///< an unattended run, or a run nobody watches
};

/// Decides whether the setup shows.
///
/// --first-run shows it even when it is done and even in an automated run.
/// Otherwise a finished setup stays hidden, then a headless check, a preferences
/// file, a benchmark, a stage run, a FARK run and an unattended run, in that order.
///
/// @param facts the command line and the preference
/// @return show, or the first reason it stays hidden
[[nodiscard]] Hold decide(const GateFacts& facts) noexcept;

/// The words a log uses after "not showing: ". Empty when the setup shows.
///
/// @param hold what decide returned
/// @return the reason; empty for show
[[nodiscard]] std::string_view hold_reason(Hold hold) noexcept;

/// One step of the setup.
enum class Step : uint8_t {
    language, ///< the language carousel
    game,     ///< which games to set up, and where each one is
    copying,  ///< the copy and its check
    online,   ///< online features
    buttons,  ///< the OA buttons over the main menu
};

/// Which walk the step line counts. The welcome is what a player who already
/// has the game sees, and what SHOW AGAIN runs. The setup is the steps a
/// player walks the first time a game is set up, counted as four: the copy is
/// part of the game step, for a game played from its own folder has none. The
/// install is the two steps that set up one more game from the Library.
enum class Walk : uint8_t {
    welcome, ///< language, online features, the OA buttons
    setup,   ///< language, the game, copying, online features, the OA buttons
    install, ///< the game and copying
    /// The setup's last two steps, counted as the setup counts them, after a
    /// game that needed no copy: it has no copying step to go back to.
    located,
};

/// What the left footer button does on every step of one walk. The host sets
/// it for the whole walk. The module does not read the preference.
enum class Leave : uint8_t {
    quit,   ///< Quit: leave, and do not record the welcome as done
    skip,   ///< Skip: record the welcome as done
    cancel, ///< Cancel: go back to the running game with nothing set up
};

/// Where a step sits on its walk's step line, and the catalogue word of its name.
struct StepPlace {
    int32_t index{1};        ///< from 1
    int32_t count{3};        ///< how many steps the walk has
    std::string_view name{}; ///< the catalogue word, such as "WELCOME"
};

/// The word a stage line and a log use for a step.
///
/// @param step the step
/// @return language, game, copying, online or buttons
[[nodiscard]] std::string_view step_token(Step step) noexcept;

/// Reads a stage line's step word.
///
/// @param token language, game, copying, online or buttons
/// @return the step; nothing for any other word
[[nodiscard]] std::optional<Step> step_named(std::string_view token) noexcept;

/// Where a step sits on a walk. A welcome never counts the game steps.
///
/// @param step the step
/// @param walk which walk
/// @return the place and the step's catalogue name
[[nodiscard]] StepPlace step_place(Step step, Walk walk) noexcept;

/// The step a walk shows before another, which Back returns to.
///
/// @param step the step
/// @param walk which walk
/// @return the step before it; nothing on the walk's first step
[[nodiscard]] std::optional<Step> step_before(Step step, Walk walk) noexcept;

/// The step a walk shows after another.
///
/// @param step the step
/// @param walk which walk
/// @return the step after it; nothing on the walk's last step
[[nodiscard]] std::optional<Step> step_after(Step step, Walk walk) noexcept;

/// Where a language card's language comes from.
enum class CardKind : uint8_t {
    built_in,  ///< a language the game ships
    installed, ///< a language pack already installed
    pack,      ///< a language pack the catalogue lists
};

/// What a catalogue pack's card is doing.
enum class PackState : uint8_t {
    ready,       ///< it can be downloaded
    downloading, ///< bytes are arriving
    checking,    ///< the signature is being checked
    failed,      ///< the download did not finish
    offline,     ///< the catalogue cannot be read, or downloads are off
};

/// Why catalogue packs are not offered as downloads.
enum class CatalogueNote : uint8_t {
    none,          ///< packs that are listed can be downloaded
    reading,       ///< the catalogue is still being read
    unread,        ///< the catalogue could not be read
    downloads_off, ///< downloads are off
};

/// One language card.
struct Card {
    std::string tag{};                 ///< the language's tag
    std::string own_name{};            ///< its name in itself
    std::string english_name{};        ///< its name in English
    CardKind kind{CardKind::built_in}; ///< where it comes from
    PackState pack{PackState::ready};  ///< a pack's progress; ignored for the others
    bool current{};                    ///< the language the game shows
    std::string size_text{};           ///< a pack's size, as the player reads it
    std::string progress_done_text{};  ///< how much has arrived
    std::string progress_size_text{};  ///< how much the pack is
    int32_t progress_done{};           ///< the bar's filled part
    int32_t progress_whole{};          ///< the bar's whole; 0 fills nothing
    std::string failure{};             ///< why a download failed, already looked up
};

/// Which kind of place a source row names.
enum class SourceMark : uint8_t {
    folder,  ///< a folder of game files
    gog,     ///< a GOG installer
    package, ///< a package
    demo,    ///< the demo installer
    disc,    ///< a disk image
    app,     ///< a macOS application
};

/// One bundle a source holds or lacks, named with its size on the place's card.
struct SourceChip {
    std::string name{}; ///< the bundle's name, already the words to show
    bool held{true};    ///< the source holds it
    std::string id{};   ///< the bundle's id, which the host matches it by; never shown
    uint64_t bytes{};   ///< how much of it is copied; 0 names no size
};

/// One place the game can be copied from. The host fills it.
struct GameSource {
    std::string token{};                 ///< the host's name for this place
    std::string title{};                 ///< the place's own name; a folder shows its path instead
    std::string detail{};                ///< the folder it is in, or a folder's own path
    SourceMark mark{SourceMark::folder}; ///< which kind of place it is
    std::string status{};                ///< a short line such as a match, or empty
    uint64_t bytes{};                    ///< what a copy from it takes; 0 names no size
    std::vector<SourceChip> chips{};     ///< what the source holds
};

/// How a game the game step offers is set up.
enum class How : uint8_t {
    locate,  ///< play from the folder it is installed in
    copy,    ///< copy it from a disc, an installer or a folder
    demo,    ///< play its demo
    not_now, ///< leave it out
};

/// One game the game step offers. The host fills it and keeps it current;
/// `tick` and `choose_how` change what the player chose.
struct GameOffer {
    std::string token{};     ///< its word in automation names, such as "totala"
    std::string name{};      ///< its name, already the words to show
    std::string title{};     ///< the step's title when it is the only game offered
    bool offered{};          ///< the step shows it
    bool ticked{};           ///< it is to be set up
    How how{How::not_now};   ///< how; not_now while it is not ticked
    std::string folder{};    ///< the folder it was located in, as the player reads it
    std::string problem{};   ///< why the folder the player located was refused, or empty
    bool ways{};             ///< the step asks how; false leaves only the places to copy from
    bool demo_offered{};     ///< a demo of it can be played
    bool demo_downloading{}; ///< the demo is arriving, so its button cancels
    bool demo_ready{};       ///< the demo is here
    std::string demo_line{}; ///< the demo's progress, or why it is unavailable
    int32_t source{-1};      ///< the chosen place to copy from; -1 is none
    std::vector<GameSource> sources{}; ///< the places it can be copied from
};

/// The most games the game step offers.
inline constexpr std::size_t most_games = 2;

/// How far one bundle of a copy has got.
enum class CopyPhase : uint8_t {
    waiting, ///< not started
    copying, ///< bytes are moving
    done,    ///< copied, and the check matches
    differ,  ///< copied, and the check differs
};

/// One bundle on the copying step.
struct CopyBundle {
    std::string name{};                  ///< the bundle's name, in the language shown
    std::string id{};                    ///< the bundle's id, which the host matches it by
    std::string amount{};                ///< what the check said of it, or empty before it
    uint64_t bytes_done{};               ///< how much of the bundle has been copied
    uint64_t bytes{};                    ///< the bundle's own size
    int32_t done{};                      ///< the bar's filled part, of this bundle alone
    int32_t whole{1};                    ///< the bar's whole
    CopyPhase phase{CopyPhase::waiting}; ///< where this bundle is
    /// The amount is a note, such as tracks the source did not hold. It is
    /// not a failure, and the bundle still counts as matched.
    bool note{false};
};

/// An archive of the base game or of an expansion that the place copied
/// from holds at another size than the game's own, as a mod or another
/// program leaves it. Such an archive stops the copy before
/// anything is copied.
struct ChangedFile {
    std::string name{}; ///< the archive's name, as the game stores it
    /// The English name of the base game or the expansion it belongs to,
    /// such as "Core Contingency"; the question shows it in the language in
    /// use.
    std::string bundle{};
    uint64_t size{};     ///< its size in the place copied from, in bytes
    uint64_t expected{}; ///< the size it should be, in bytes
};

/// The copying step's progress. The host keeps it current.
struct CopyView {
    /// The step's title, a catalogue text that names the game copied.
    std::string title{"Copying Total Annihilation"};
    /// The step's title once the copy is checked, a catalogue text.
    std::string ready_title{"Total Annihilation is ready"};
    /// The short game name for a wide title in the classic look at Compact.
    std::string compact_name{};
    /// Where the copies go, a catalogue text.
    std::string destination{"To Games and Expansions in Documents › Open Annihilation"};
    int32_t game{1};         ///< which of the games copied one after the other this is, from 1
    int32_t games{1};        ///< how many games are copied
    std::string next_game{}; ///< the game copied after this one, already looked up; empty for none
    std::string from{};      ///< where the bytes are read from
    std::string overall{};   ///< how far the whole copy, or its check, has got
    std::string remaining{}; ///< about how long is left, or empty
    int32_t done{};          ///< the overall bar's filled part, as `overall` counts it
    int32_t whole{1};        ///< the overall bar's whole
    std::vector<CopyBundle> bundles{}; ///< one row a bundle
    bool running{};                    ///< a copy is under way
    bool opening{};                    ///< it is still opening the place, so nothing is counted
    bool paused{};                     ///< the copy is paused
    bool checked{};                    ///< the copy has finished and been checked
    std::string verdict{};             ///< what the check said, when it has
    bool hashing{};                    ///< the check after the bytes is running
    uint32_t check_done{};             ///< files the check has considered
    uint32_t check_total{};            ///< files the check will consider
    bool bytes_landed{};               ///< the bytes finished, whether or not the check did
    /// The archives that stopped the copy, in the game's order. While there
    /// are any, the step asks over itself (changed_question) whether to
    /// choose another place to copy from or to leave.
    std::vector<ChangedFile> changed{};
    /// The title, the reason and the advice of that question, catalogue texts that name the
    /// game copied.
    std::string changed_title{"Your Total Annihilation has been changed"};
    std::string changed_reason{
        "Some of its files are not the size they are in Total Annihilation 3.1c and its "
        "expansions. A mod or another program may have changed them."
    };
    std::string changed_advice{
        "Open Annihilation needs a fresh Total Annihilation install, without mods, to set up "
        "its copy. Nothing has been copied. Choose another place to copy from."
    };
};

/// What the steps show. The host keeps it current.
struct Model {
    Step step{Step::language}; ///< the step on screen
    Walk walk{Walk::welcome};  ///< which step line this walk uses
    /// Quit on a first start that has nothing to return to. Skip on a re-run,
    /// and on the welcome a player who already has the game sees. The same
    /// word on every step of the walk.
    Leave leave{Leave::skip};
    /// A key opened this walk, as when the setup's window went on over the
    /// menu, so its first step shows the focus ring.
    bool opened_by_key{};
    std::vector<Card> cards{};                 ///< the carousel, built-in languages then packs
    std::array<GameOffer, most_games> games{}; ///< the games the game step offers
    CopyView copy{};                           ///< the copying step
    /// The check a registry asks for before it hands out a demo, over the
    /// game step: the window the Library shows. Its buttons answer as
    /// Ask::answer_check. None while no check waits.
    std::optional<kit::Question> check{};
    bool controller{};                            ///< a controller is connected, so the hint shows
    bool online_on{true};                         ///< Turn on online features is chosen
    CatalogueNote catalogue{CatalogueNote::none}; ///< why packs stay offline
    kit::Rect library_button{};                   ///< the Library button, in the screen's points
    kit::Rect settings_button{};                  ///< the Settings button, in the screen's points
    int32_t library_count{};                      ///< the number the Library button shows
    /// The game the sample Library plays, whose menu is behind it.
    library::GameSlot sample_game{library::GameSlot::totala};
    library::Games sample_games{};                 ///< the player's games, on its Games page
    formats::oamod::EngineVersion sample_engine{}; ///< the version that is running, in its header
    std::string sample_own{};                      ///< the sample Library's language, in itself
    std::string sample_english{};                  ///< that language's English name
    /// How the sample Library looks its words up. The same hook the live
    /// Library uses: each pattern from the Library's texts, whole, then filled.
    /// Empty shows those words in English.
    library::TextHooks sample_text{};
    /// The game runs in a window, whose own title bar names it, so the
    /// header leaves out the mark and "Open Annihilation". Full screen
    /// keeps them.
    bool windowed{};
};

/// The room the setup lays out in on a large window, in points: 960 by 540,
/// a 1920 by 1080 screen at 2x. A larger window draws this room larger, so
/// the setup's words, buttons and cards grow with the window together.
inline constexpr kit::Point setup_room{960, 540};

/// Returns the scale the setup is drawn at in a room of window pixels.
///
/// The scale is the largest at which the room still holds setup_room, so
/// a larger window draws the same arrangement larger. It is never below
/// `least_percent`, the display's density or the Interface size in effect,
/// and never below 100: a room smaller than setup_room is laid out in its
/// own points, Compact below 960 by 540. Without fractional scales the
/// largest whole step that holds setup_room is taken.
///
/// @param room_width the room's width, in window pixels
/// @param room_height the room's height, in window pixels
/// @param least_percent the smallest scale, in percent
/// @param fractional true when the setup can be drawn at a fraction, on the smooth form
/// @return the scale, in percent
[[nodiscard]] int32_t setup_scale_percent(
    int32_t room_width, int32_t room_height, int32_t least_percent, bool fractional
) noexcept;

/// Returns the frame the setup lays out in on a room of window pixels: the
/// room at setup_scale_percent, in whole points.
///
/// @param room_width the room's width, in window pixels
/// @param room_height the room's height, in window pixels
/// @param least_percent the smallest scale, in percent
/// @param fractional true when the setup can be drawn at a fraction, on the smooth form
/// @return the frame, from the room's top left
[[nodiscard]] kit::Frame setup_frame(
    int32_t room_width, int32_t room_height, int32_t least_percent, bool fractional
) noexcept;

/// Returns the frame the setup lays out in on a canvas, over either game's
/// main menu.
///
/// With the Interface size at Auto the scale is setup_scale_percent's, never
/// below the canvas's own scale, with fractions while Auto offers them. A
/// size the player chose is kept as it is.
///
/// @param canvas the canvas, its safe insets and the scale of the layer on it
/// @param interface_percent the Interface size, as kit::layer_viewport takes it
/// @return the frame, from the top left of the canvas's clear room
[[nodiscard]] kit::Frame
setup_frame(const kit::Viewport& canvas, int32_t interface_percent) noexcept;

/// How long a finished, matching copy shows the countdown on Continue.
inline constexpr int32_t copy_continue_wait_ms = 3000;

/// How far a list of a step scrolls for a notch of the wheel and for Up or
/// Down, in points.
inline constexpr int32_t list_step = 2 * kit::compact_metrics.small_line;

/// Where a step's list is scrolled, and the press that drags it.
///
/// A list that does not fit between what is above it and the lines under
/// it scrolls in the room left. Until the player scrolls it, it shows the
/// row it follows: the chosen place on the game step, the bundle being
/// copied on the copying step.
struct ListScroll {
    /// How far the list is moved up, in points: where the player left it,
    /// and where following starts from.
    int32_t offset{};
    /// The player scrolled the list, so it stays where they left it.
    bool held{};
    kit::WheelCarry wheel{}; ///< the part of a turn of the wheel not yet scrolled
    bool dragging{};         ///< a press on the list or its scroll bar is held
    bool by_bar{};           ///< the press is on the scroll bar, so the thumb follows it
    int32_t press_y{};       ///< where the press went down, in points
    int32_t press_offset{};  ///< how far the list was moved up then, in points
};

/// The setup's controls and motion between layouts.
struct Session {
    Model model{};                  ///< what the steps show
    kit::CarouselModel carousel{};  ///< which card is selected, and the move
    kit::CarouselDrag drag{};       ///< a press on the carousel
    kit::Interaction interaction{}; ///< the pointer and the focus
    uint32_t pulse_ms{};            ///< how long Start playing, or a bar that waits, has moved
    bool focus_ready{};             ///< the focus has been placed for this step
    /// The player's last press was a key, so the next step opens with its ring.
    bool by_keys{};
    /// Milliseconds left before Continue presses itself. Negative means the
    /// countdown is not running. Zero means the moment has come.
    int32_t copy_continue_ms{-1};
    /// The copy was under way on this visit, so a clear check may count down.
    /// Coming back to a copy that already finished does not count down again.
    bool copy_continue_armed{false};
    /// The player did something, so the countdown stays off.
    bool copy_continue_stopped{false};
    ListScroll source_list{}; ///< the game step's places
    ListScroll copy_list{};   ///< the copying step's bundles
};

/// Counts the games the game step offers.
///
/// @param model the model
/// @return how many are offered
[[nodiscard]] std::size_t offered_games(const Model& model) noexcept;

/// Sets how a game is set up, and ticks it, or unticks it for `not_now`.
///
/// @param[in,out] offer the game
/// @param how how it is set up
void choose_how(GameOffer& offer, How how) noexcept;

/// Ticks a game or unticks it. A game just ticked is set up the first way
/// that has all it needs: from the folder it was located in, from the places
/// found to copy from, or else by locating it.
///
/// @param[in,out] offer the game
/// @param ticked true to set it up
void tick(GameOffer& offer, bool ticked) noexcept;

/// Tells whether a game has all its chosen way needs: the folder, a place to
/// copy from, or the demo.
///
/// @param offer the game
/// @return true when it can be set up; false for `not_now`
[[nodiscard]] bool offer_ready(const GameOffer& offer) noexcept;

/// Tells whether the game step can go on: a game is ticked, and every ticked
/// game is ready.
///
/// @param model the model
/// @return true when Next takes a press
[[nodiscard]] bool games_ready(const Model& model) noexcept;

/// What the player asked the host to do.
enum class Ask : uint8_t {
    none,            ///< the picture may have changed; nothing was asked
    skip,            ///< Skip: the welcome is done
    back,            ///< Back
    advance,         ///< Next, or Start playing
    pick,            ///< the selected language card
    cancel_download, ///< Cancel download
    retry_download,  ///< Retry
    choose_on,       ///< Turn on online features
    choose_off,      ///< Not now
    tick_game,       ///< a game was ticked or unticked; the model already says which
    choose_how,      ///< a way to set a game up was pressed; the host applies it
    locate,          ///< a place to copy from was asked for, for one game
    answer_check,    ///< a button of the check was pressed; index is its place
    pause_copy,      ///< Pause, or continue a paused copy
    cancel_copy,     ///< Cancel the copy and return to the game step
    quit,            ///< Quit or Cancel, leaving the games as they are
};

/// What a key, a pointer or a tick did.
struct Outcome {
    Ask ask{Ask::none}; ///< what the host should do
    /// The card when ask is pick; the game when it is about one; the check's button.
    int32_t index{-1};
    How how{How::not_now}; ///< the way pressed, when ask is choose_how
    bool redraw{};         ///< what the screen draws changed
    bool pass{};           ///< the screen did not take it
};

/// A laid-out step.
struct Scene {
    int32_t width{};                         ///< the window's width, in points
    int32_t height{};                        ///< the window's height, in points
    kit::DisplayList list{};                 ///< what is drawn, and the controls
    kit::Rect well_inset{};                  ///< where the sample Library is scaled; empty for none
    bool sample{};                           ///< the well draws the sample Library
    kit::Rect carousel{};                    ///< the carousel's band and pager
    kit::Rect previous{};                    ///< the previous arrow
    kit::Rect next_arrow{};                  ///< the next arrow
    std::vector<kit::CarouselSlot> places{}; ///< the cards that show
    kit::Rect coach_library{};               ///< the Library coach card
    kit::Rect coach_settings{};              ///< the Settings coach card
    kit::Rect title{};        ///< the large centred title; empty when the step has none
    std::string title_text{}; ///< the title's words
    /// the class the sample Library is laid out at
    kit::SizeClass sample_class{kit::SizeClass::compact};
    /// The step's list while it scrolls: its view, its scroll bar, and how
    /// far it is moved up. The view is empty when the whole list fits.
    kit::ScrollArea list_scroll{};
    /// The first item of the dim under a question over the step; 0 when no
    /// question is. The step's own parts, its title among them, are drawn
    /// first. The question's buttons are the list's only controls then.
    std::size_t over_from{};
    /// The question over the step, centred in the window; empty when none is.
    kit::Rect question{};
    /// The question's parts, in points from its top left corner, drawn there
    /// over the dim.
    kit::DisplayList question_list{};
    kit::Rect code{};        ///< the check's code, in the question's points; empty for none
    std::string code_text{}; ///< its characters, drawn in a title's size
};

/// The left footer button: Skip, Quit or Cancel, as the host set Leave.
inline constexpr kit::ControlId skip_id = 1;
/// Back.
inline constexpr kit::ControlId back_id = 2;
/// Next.
inline constexpr kit::ControlId next_id = 3;
/// The carousel's previous arrow.
inline constexpr kit::ControlId previous_id = 4;
/// The carousel's next arrow.
inline constexpr kit::ControlId next_card_id = 5;
/// Cancel download.
inline constexpr kit::ControlId cancel_id = 6;
/// Retry.
inline constexpr kit::ControlId retry_id = 7;
/// Turn on online features.
inline constexpr kit::ControlId on_id = 8;
/// Not now.
inline constexpr kit::ControlId off_id = 9;
/// Start playing.
inline constexpr kit::ControlId start_id = 10;
/// The button that asks for a place to copy the first game from. `another_id`
/// numbers each game's.
inline constexpr kit::ControlId locate_id = 11;
/// Choose another place, on the question a changed install asks.
inline constexpr kit::ControlId changed_choose_id = 12;
/// That question's Quit, Skip or Cancel, as the host set Leave.
inline constexpr kit::ControlId changed_leave_id = 13;
/// That question's text, which takes no press and which automation reads.
inline constexpr kit::ControlId changed_text_id = 14;
/// The language cards, one stop. Tab leaves the group; the arrows move
/// inside it. Card n is still card_id + n.
inline constexpr kit::ControlId language_cards_id = 15;
/// The first game's tick. Game n's is tick_id + n.
inline constexpr kit::ControlId tick_id = 16;
/// The button that asks for a place to copy the second game from.
inline constexpr kit::ControlId second_locate_id = 18;
/// The line beside Next that says why it takes no press. It takes no press
/// itself, and automation reads it.
inline constexpr kit::ControlId missing_id = 19;
/// The first language card. Card n is card_id + n.
inline constexpr kit::ControlId card_id = 20;
/// The first source row. Source n is source_id + n, counted over the places
/// of every game that lists them, in the games' order.
inline constexpr kit::ControlId source_id = 40;
/// The first game's first way. Way h of game n is way_id + n * ways_count + h.
inline constexpr kit::ControlId way_id = 200;
/// The check's first button. Button n is check_id + n.
inline constexpr kit::ControlId check_id = 190;
/// The check's text, which takes no press and which automation reads.
inline constexpr kit::ControlId check_text_id = 194;
/// The check's code, which takes no press and which automation reads.
inline constexpr kit::ControlId check_code_id = 195;
/// How many ways a game has, not_now among them.
inline constexpr int32_t ways_count = 4;

/// Returns the number of the button that asks for a place to copy a game from.
///
/// @param game the game's index in the model
/// @return the control's number
[[nodiscard]] constexpr kit::ControlId another_id(std::size_t game) noexcept {
    return game == 0 ? locate_id : second_locate_id;
}

/// Returns the number of the button of one way to set a game up.
///
/// @param game the game's index in the model
/// @param how the way
/// @return the control's number
[[nodiscard]] constexpr kit::ControlId way_control(std::size_t game, How how) noexcept {
    return way_id + static_cast<int32_t>(game) * ways_count + static_cast<int32_t>(how);
}

/// The most changed archives the question names one by one. With more, it
/// names one fewer and counts the rest, which the game's log names, so the
/// question fits the setup's smallest window in every language.
inline constexpr std::size_t changed_files_shown = 6;

/// The question the copying step asks when the place copied from holds an
/// archive of the base game or of an expansion at another size than Total
/// Annihilation 3.1c's.
///
/// It says the game's files there have been changed, as a mod or another
/// program changes them, names each archive with the base game or the
/// expansion it is from, its size there and the size it should be, says
/// that Open Annihilation needs a fresh install without mods to set up its
/// copy and that nothing was copied, and asks where to go next. Past
/// changed_files_shown archives the rest are counted in one line.
/// Choose another place, marked and in the accent, goes back to the game
/// step, and so do Escape and No; the walk's Quit, Skip or Cancel is beside it. Its
/// words are in the language shown.
///
/// @param model the walk's leave word and the copy's changed archives
/// @param size_class the class the question is laid out at
/// @return the question; its buttons are Choose another place, then the walk's leave word
[[nodiscard]] kit::Question changed_question(const Model& model, kit::SizeClass size_class);

/// Tells whether a copy ended without being made, and its verdict says why.
/// The step then offers to choose another place.
///
/// @param copy the copying step's progress
/// @return true when the copy failed
[[nodiscard]] bool copy_failed(const CopyView& copy) noexcept;

/// Says why catalogue packs are not offered, or that they are.
///
/// @param online downloads are on
/// @param readable a catalogue has been read
/// @param reading a catalogue is still being read, so nothing is known to be wrong
/// @return the note the language step shows
[[nodiscard]] CatalogueNote catalogue_note(bool online, bool readable, bool reading) noexcept;

/// Tells whether the note keeps the packs from being downloaded.
///
/// @param note the note
/// @return true when the packs' cards say Offline
[[nodiscard]] bool packs_offline(CatalogueNote note) noexcept;

/// Tells whether a download is running, so Next stays disabled.
///
/// @param model the model
/// @return true while a pack is downloading or being checked
[[nodiscard]] bool download_busy(const Model& model) noexcept;

/// Holds the carousel's count and selection inside the cards.
///
/// @param[in,out] session the session
void bind(Session& session) noexcept;

/// Lays one step out.
///
/// @param session the model and the carousel
/// @param frame the room, its class and its scale
/// @param fonts the fonts texts are measured in; null estimates them
/// @return the scene
[[nodiscard]] Scene
lay_out(const Session& session, const kit::Frame& frame, const kit::Fonts* fonts);

/// Writes a size as every step does, in three digits, such as "174 MB".
///
/// @param bytes the size
/// @return the words, in the language in use
[[nodiscard]] std::string size_words(uint64_t bytes);

/// Names the place being opened until the copy can report its progress.
///
/// @param copy the current copy
/// @return the line in the language in use
[[nodiscard]] std::string copy_progress_text(const CopyView& copy);

/// Tells whether the step on screen moves with nothing pressed, as the bar
/// does while a copy opens its place. The host then draws it each frame.
///
/// @param session the session
/// @return true while it moves
[[nodiscard]] bool moves_by_itself(const Session& session) noexcept;

/// Advances the carousel's move, Start playing's pulse, and the copying
/// step's countdown.
///
/// The countdown starts only after a copy that was under way on this visit
/// has been checked and matches. It waits `copy_continue_wait_ms`, then
/// reaches zero. The host moves on when it sees zero.
///
/// @param[in,out] session the session
/// @param dt_ms how much time passed, in milliseconds
void tick(Session& session, uint32_t dt_ms) noexcept;

/// Stops the copying step's countdown. A countdown that is not running is
/// left as it is, so a press before the check does not block a later one.
///
/// @param[in,out] session the session
/// @return true when a countdown was running and is now stopped
bool stop_copy_continue(Session& session) noexcept;

/// Forgets the copying step's countdown, including one the player stopped,
/// and where the player scrolled its list, so the list follows the copy
/// again. A host calls it each time the copying step opens.
///
/// @param[in,out] session the session
void reset_copy_continue(Session& session) noexcept;

/// Places the focus once per step: on the choice that is made now, or on the
/// button that goes on. The ring shows when a key opened the step, or
/// when `show` is set. On the language step a focus that is already on a card
/// follows the card the carousel turns to. A focus on a control that is
/// switched off moves to the one the step opens on.
///
/// @param[in,out] session the session
/// @param list the scene's controls
/// @param show true draws the ring however the step was opened
void ensure_focus(Session& session, const kit::DisplayList& list, bool show = false);

/// Where a finger is.
enum class PointerKind : uint8_t {
    move, ///< the pointer moved
    down, ///< a press went down
    up,   ///< a press came up
};

/// Takes a pointer. On the game and copying steps a press on a list's scroll
/// bar, or on the list where no control takes it, drags the list while it
/// does not fit.
///
/// @param[in,out] session the session
/// @param scene the layout the press lands on
/// @param kind where the finger is
/// @param at the finger, in the screen's points
/// @param finger_reach how far a finger may lie from a control; 0 for a mouse
/// @param clicks how many presses landed as one; 2 or more is a double-click
/// @return what the setup did
[[nodiscard]] Outcome pointer(
    Session& session,
    const Scene& scene,
    PointerKind kind,
    kit::Point at,
    int32_t finger_reach,
    uint8_t clicks = 1
);

/// Takes a key. Escape does nothing on the language step, goes back on the
/// game step and the online step, and cancels a copy that is still running.
/// On the game step of an install, which has no step before it, Escape is
/// Cancel.
/// On the buttons step Escape and Enter finish the walk, but Enter on Back
/// goes back. The first key shows the focus ring, and Tab does nothing more
/// then; the ring stays after Enter. Enter on the language in use, or on the
/// online choice that is on, goes on as Next does. While a list of the
/// game or copying step does not fit, Page Up, Page Down, Home and End
/// scroll it, and on the copying step Up and Down do too.
///
/// @param[in,out] session the session
/// @param scene the layout
/// @param pressed the key
/// @return what the setup did
[[nodiscard]] Outcome key(Session& session, const Scene& scene, kit::Key pressed);

/// Takes a turn of the wheel. On the language step a turn away from the
/// player moves to the previous card, and toward the player to the next.
/// One card does not move. On the game and copying steps a turn scrolls a
/// list that does not fit, list_step a notch. Any other step swallows the
/// turn.
///
/// @param[in,out] session the session
/// @param scene the layout
/// @param notches how far the wheel turned; positive is away from the player
/// @return what the setup did
[[nodiscard]] Outcome wheel(Session& session, const Scene& scene, float notches);

/// Words of the sample Library, one a line: the Games and Mods tabs and
/// Playing, looked up through the model's text hook, then the game it plays
/// and the version in its header.
///
/// The picture well draws the same Library. A hook that marks each text
/// changes these words; an empty hook leaves them in English.
///
/// @param model the sample's game and language and its text hook
/// @return the looked-up words
[[nodiscard]] std::string sample_words(const Model& model);

/// Draws a laid-out step. On the buttons step the dim leaves both buttons clear.
/// The sample Library is drawn into the picture well when the scene asks.
///
/// @param canvas where it is drawn
/// @param scene the layout
/// @param session the focus, the pulse and the sample's language
void draw(const kit::Canvas& canvas, const Scene& scene, const Session& session);

/// A coach card's width at a size class: 220, 260 or 300 points.
///
/// @param size_class the class
/// @return the width, in points
[[nodiscard]] int32_t coach_card_width(kit::SizeClass size_class) noexcept;

/// Where the two coach cards sit.
struct CoachCards {
    kit::Rect library{};  ///< the Library card
    kit::Rect settings{}; ///< the Settings card
};

/// Places the two coach cards so neither covers a button, the other card, or `blocked`.
///
/// Each card is tried on the right, then the left, then below, then above. The
/// Library card is placed first.
///
/// @param room the rectangle both cards must lie in
/// @param blocked a rectangle neither card may cover, such as the left panel; empty for none
/// @param library_button the Library button
/// @param settings_button the Settings button
/// @param card_width each card's width, in points
/// @param library_height the Library card's height, in points
/// @param settings_height the Settings card's height, in points
/// @return the two cards
[[nodiscard]] CoachCards place_coaches(
    const kit::Rect& room,
    const kit::Rect& blocked,
    const kit::Rect& library_button,
    const kit::Rect& settings_button,
    int32_t card_width,
    int32_t library_height,
    int32_t settings_height
) noexcept;

} // namespace oa::ui::first_run
