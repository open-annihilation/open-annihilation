// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// State shared by the shell callbacks during one run.
#pragma once

#include "cinema.hpp"
#include "input_script.hpp"
#include "lan.hpp"
#include "match_keys.hpp"
#include "menu_controls.hpp"
#include "menu_panels.hpp"
#include "pad_menus.hpp"
#include "picture_pace.hpp"
#include "run_keys.hpp"
#include "runtime_frame_stats.hpp"
#include "runtime_game_surface.hpp"
#include "runtime_photo.hpp"
#include "oa/kingdoms/ui/screens_mainmenu/menu_movie.hpp"
#include "terrain.hpp"

#include "oa/app/content/campaign_packs.hpp"
#include "oa/app/shell/game_hooks.hpp"
#include "oa/present/spoken_rules.hpp"
#include "oa/app/shell/language_packs.hpp"
#include "oa/app/shell/web_address_opener.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/shell.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/system.hpp"
#include "oa/kingdoms/ui/touch.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/map_previews/map_previews.hpp"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::app::package_install {
struct ChangeOptions;
}

namespace oa::kingdoms::app {

struct MatchFinish;
struct SkirmishMatch;
class MatchEnd;
struct Launch;
struct PausedBattle;
struct SetupPickers;
struct BrainLabHost;
struct LiveBench;
class GameSound;

/// How a run opens web addresses. The run's own opener goes with it.
struct WebLinks {
    /// Makes links with no opener installed.
    WebLinks() = default;
    WebLinks(const WebLinks&) = delete;
    WebLinks& operator=(const WebLinks&) = delete;

    /// Takes the run's opener away (oa::app::uninstall_web_address_opener).
    ~WebLinks() { oa::app::uninstall_web_address_opener(opener); }

    /// The addresses a run nobody watches asked for. The opener writes here.
    std::vector<std::string> requests{};
    oa::app::WebAddressOpener opener{};
};

struct Runtime {
    /// Starts a session with no book or match selected.
    ///
    /// @param run_services what the engine does for the run, which they outlive
    explicit Runtime(oa::ui::game_switch::GameServices& run_services);
    /// Releases a running battle before its assets and display.
    ~Runtime();

    /// What the engine does for this run: the games, the settings, the language,
    /// the game's copied files and a new release.
    oa::ui::game_switch::GameServices& services;
    std::filesystem::path folder{};
    /// The player's Keys.tdf. Its directory holds that file alone.
    std::filesystem::path custom_keys{};
    /// Preferences selected for this run, or the player's own file when absent.
    std::optional<std::filesystem::path> preferences_file{};
    /// Bare language word from the command line. Empty when the command named none.
    std::string interface_language{};
    bool headless{false};
    /// Load walked chapters and end each at tick 0. Copied from Launch.
    bool campaign_walk{false};
    /// Limited chapters of the selected book, then stop.
    int campaign_chapters{0};
    bool campaign_defeat{false};
    bool campaign_revisit{false};
    bool campaign_open_only{false};
    /// Walk the Iron Plague instead of starting with the Book of Darien.
    bool campaign_iron{false};
    /// Open the walked book on its last chapter.
    bool campaign_final{false};
    /// Outcome the campaign walk forces after the mission has loaded.
    bool campaign_win{true};
    const oa::app::FolderOpenerHooks* opener{};
    WebLinks web_links{};
    /// How long a change to the player's packages waits for files another
    /// program holds, and its hooks; null for the usual.
    const oa::app::package_install::ChangeOptions* package_timing{};
    bool demo{};
    bool skip_intro{};
    bool intro_played{};
    /// The logo waits until the first welcome ends. A later start plays it at once.
    bool intro_after_pages{};
    /// The name shown in the window and the start report.
    std::string_view title{oa::platform::kingdoms().name};
    /// The main menu's version line when it names this build as well as the game.
    /// `version` points here once that line is filled, and the string is not changed after.
    std::string version_line{};
    std::string_view version{version_text};
    std::filesystem::path snapshot{};
    std::string terrain_map{};
    std::optional<std::size_t> match_ticks{};
    std::optional<uint32_t> seed{};
    std::filesystem::path trace_digest{};
    bool give_orders{};
    std::string terrain_report{};
    /// The card of a run with no window, opened when a battle asks for it.
    BattleCard windowless_card{};
    GroundPicture ground{};
    /// Where the window keeps its renderer records.
    oa::app::RecordsPlace renderer_records{};
    bool match_completed{};
    bool showing_battle{};
    bool recording_lost{}; ///< the player was told that this battle's recording is not whole
    /// Why the recording of a battle that has ended is not whole, until the player is told.
    std::string earlier_recording{};
    bool close_requested{}; ///< a window close during loading waits for the battle
    /// A finger has landed during this battle, so the touch overlay stays up.
    bool touch_finger{};
    /// A gamepad button or a grip key has been used during this battle.
    bool touch_pad{};
    /// The overlay screen last reported, or null before the first one.
    const char* touch_screen{};
    /// The overlay scale last reported, in thousandths.
    int32_t touch_scale{};
    /// The shared overlay for this battle.
    oa::kingdoms::ui::touch::Overlay touch{};
    /// The overlay is holding Shift or Ctrl in the battle (a latch or FORCE).
    bool touch_modifiers_held{};
    /// The left-handed preferences and the hold delay have been read for this run.
    bool touch_hand_read{};
    bool touch_left{};
    bool pad_left{};
    /// How long a gamepad button with a tap is held before it has none, in milliseconds.
    uint32_t touch_hold_ms{oa::ui::pad_controls::default_hold_ms};
    /// What one finger's drag over the battlefield does.
    oa::ui::engine_settings::TouchDrag touch_drag{};
    /// A touch control gives a short vibration. On, which is what the desktop does with no hook.
    bool touch_haptics{true};
    /// QUEUE and ADD turn off after one action.
    bool touch_latch_one_action{};
    /// Touch control size, 1 for Standard.
    float touch_control_scale{1};
    /// Controller settings the menus and the battle's pad HUD read.
    oa::ui::pad_controls::PadSettings pad_settings{};
    /// The pad in use, for Button prompts. A check may set it; a real pad replaces it.
    oa::ui::pad_controls::PadType pad_type{oa::ui::pad_controls::PadType::standard};
    /// The player's key repeat. Both zero means a held pad direction uses the menu defaults.
    uint32_t repeat_delay_ms{};
    uint32_t repeat_rate{};
    /// The last rumble a menu pointer tick asked for. Empty when Haptics is Off.
    std::optional<oa::ui::pad_controls::Rumble> pad_rumble{};
    /// Where the pad's trackpad last clicked in a menu.
    std::optional<std::pair<int32_t, int32_t>> pad_menu_click{};
    /// A check's pad sample for the next menu frame. The frame reads it once.
    bool pad_sample_set{};
    pad_menus::Sample pad_sample{};
    pad_menus::Motion pad_motion{};

    /// Set while advance_pad_menus is giving the menu its events.
    struct PadPoll {
        bool on{};       ///< the poll is in progress
        bool in_event{}; ///< one of its events is inside the menu
        bool changed{};  ///< one of them changed the menu
        bool stop{};     ///< the frame returns at once
        bool done{};     ///< the menu finished; take no further pad event
    };

    PadPoll pad_poll{};
    /// Where the pad last put the system pointer, in menu pixels.
    int32_t pad_warp_x{};
    int32_t pad_warp_y{};
    /// The next mouse move at that place is the pad's own, not the player's.
    bool pad_warp_pending{};
    /// How many of those moves were left out.
    uint32_t pad_warp_ignored{};
    /// A mouse move that was the player's own has been taken.
    bool pointer_from_player{};
    /// The language changed in this run, so the help line is reported.
    bool note_help{};
    /// Recording this run is watching. Empty while the player is in the battle.
    std::filesystem::path play_demo{};
    /// Jumps `--replay-seek` asked for while this recording plays.
    std::vector<RecordingSeek> recording_seeks{};
    /// File `--net-record` named for the next network game's recording.
    std::filesystem::path net_record{};
    /// Name typed with `.record` for the recording of the game in the battle room.
    std::string recording_name{};
    /// Recording readied for watching in this run's battle, when watching.
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch{};
    /// F2 is showing the playback menu over the battle.
    bool playback_menu{};
    const Launch* launch{};
    /// The key layout `--keys` or `--keys-reset` chose for this run.
    RunKeys run_keys{};
    /// The address typed on the Join screen, including an empty edit.
    std::string join_target{};
    bool join_target_set{false};
    /// Mutators this run plays, resolved once from the launch.
    std::vector<oa::data::mutators::ResolvedMutator> mutators{};
    /// The Mutators folder those were resolved from.
    std::filesystem::path mutators_folder{};
    /// Where Kingdoms keeps its saves, recordings and fetched maps. Installed
    /// packages are in `packages_folder` instead.
    std::filesystem::path user_folder{};
    /// True when `--no-mutators` refused the list: a saved account is not applied.
    bool no_mutators{false};
    /// Only the first main menu checks what an interrupted game left.
    bool mutator_crash_offered{};

    /// The mutators the launch named, kept once a player chooses others in a
    /// room. A campaign and a battle the War Room launches play these: a
    /// room's list is that room's.
    struct LaunchMutators {
        std::vector<oa::data::mutators::ResolvedMutator> chosen{}; ///< the list, top first
        bool none{false};                                          ///< `--no-mutators` refused one
    };

    std::optional<LaunchMutators> launch_mutators{};

    /// @return the mutators the launch named, whatever a room chose since
    const std::vector<oa::data::mutators::ResolvedMutator>& launched_mutators() const {
        return launch_mutators ? launch_mutators->chosen : mutators;
    }

    /// What the mutator and brain pickers list and keep for the rooms. Made
    /// when a room first shows them.
    std::shared_ptr<SetupPickers> setup_pickers{};
    /// Brain Lab over this run (runtime_brain_lab.hpp), made when it is first asked for.
    std::shared_ptr<BrainLabHost> brain_lab{};
    /// The mod folder layered over the game data. Empty plays the installation.
    std::filesystem::path mod_folder{};
    /// The profile file `--mod` named. Empty resolves the folder's own file.
    std::filesystem::path mod_file{};
    /// The profile this run plays. Null plays the side the original game ships.
    std::shared_ptr<const oa::data::mod_profile::ModProfile> profile{};
    /// The standard hacks as that profile resolves them, in the registry's order; empty for
    /// none on.
    std::vector<oa::data::mod_profile::HackState> profile_hacks{};
    /// What the profile is resolved from again when the player changes its hacks. Empty without
    /// a profile, when 4.0BB's own is.
    std::optional<oa::app::ProfileSource> profile_source{};
    /// The view's standard hacks in effect: the profile's with the player's own changes
    /// (apply_hack_overrides).
    oa::data::mod_profile::UiRules ui_rules{};
    /// The profile the next battle plays by: `profile` with the player's own changes of its hacks.
    /// Null plays by 4.0BB's rules.
    std::shared_ptr<const oa::data::mod_profile::ModProfile> latest_profile{};
    /// The profile the open room or battle plays by (play_latest_profile). A save, a room and a
    /// battle's rules all come from this one.
    std::shared_ptr<const oa::data::mod_profile::ModProfile> played_profile{};
    /// The player's changes that were left out as they were last applied, one a line.
    std::vector<std::string> refused_overrides{};
    /// The profile file the diagnostics name. Empty when this run has no profile.
    std::filesystem::path profile_file{};
    /// True when `--check-map-side` was given.
    bool check_map_side{false};
    /// The map side check's one line. Empty when that check did not run.
    std::string map_side_report{};
    std::unique_ptr<PausedBattle> paused{};
    /// What the cursor covers in the battle's frame: a box over the battle leaves it out.
    CursorGround under_cursor{};
    int32_t battle_x{};
    int32_t battle_y{};
    /// What the player did while the battle loaded, for the battle's next frame.
    std::vector<MenuEvent> loading_input{};
    /// Numpad pointer events for the menu, taken with this frame's other input.
    std::vector<MenuEvent> pointer_key_events{};
    std::optional<std::size_t> frame_limit{};
    /// The battle a bench plays in this window; null in any other run.
    std::shared_ptr<LiveBench> live_bench{};
    /// The steps of the input file, and the next one to give.
    InputScript script{};
    BattleKeyboard keyboard{};
    platform::Options options{};
    std::size_t next_step{0};
    /// Held scancodes across steps without an SDL event queue.
    std::array<bool, oa::app::automation::scancode_limit> held_keys{};

    /// Letters that held keys typed in a local connection box and that have not come as text yet.
    std::string connection_letters{};

    /// The newest of those letters is the last thing done, so the key's text can still replace it.
    bool connection_letter_last{};

    /// Owned first so reverse destruction tears down sound, cinema and every
    /// audio stream before the window finishes SDL.
    std::unique_ptr<Window> window{};
    std::unique_ptr<oa::AssetStore> store{};
    std::unique_ptr<GameSound> sound{};
    Cinema cinema{};
    std::size_t archives_mounted{0};
    oa::kingdoms::ui::shell::OpenedScreen screen{};
    /// The terrain snapshot or the menu with the cursor over it.
    std::optional<present::surface::Frame> frame{};
    /// The background alone, which each drawing of the menu starts from.
    std::optional<present::surface::Frame> background_frame{};
    /// The background with the controls as they are now, without the cursor.
    std::optional<present::surface::Frame> composed{};
    /// The screen's first control, as the file gives it.
    oa::formats::gui::Widget root{};
    /// The picture files and fonts read so far.
    PictureCache pictures{};
    /// The message and the menu as it stood when the box opened.
    MessageSource messages{};
    ui::screens_dialogs::Display display{};
    ui::screens_dialogs::Screen message_box{display};
    std::shared_ptr<MenuInput> requester{};
    std::optional<present::surface::Frame> behind_dialog{};
    /// The room behind a map dialog while a message covers that dialog.
    std::optional<present::surface::Frame> requester_background{};
    /// Where the pointer stood when the map box covered the network room, whose panel is made
    /// anew once the box is gone.
    std::array<int32_t, 2> map_box_pointer{};
    /// The menu's controls as window records, and what input does to them.
    std::unique_ptr<MenuPanels> panels{};
    std::shared_ptr<MenuInput> menu{};
    /// Main menu kept under the pause or setup menu, when open.
    std::shared_ptr<MenuInput> covered_menu{};
    oa::formats::gui::Widget panel_root{};
    /// The skirmish setup's edited room, which a battle started from it returns to.
    std::unique_ptr<ui::screens_skirmish::Battle> setup_battle{
        std::make_unique<ui::screens_skirmish::Battle>()
    };
    ui::screens_skirmish::PlayerProfiles player_profiles{};
    std::unique_ptr<ui::screens_skirmish::Setup> skirmish{};
    /// The list row last pressed in setup, for a second press on the same row.
    int32_t setup_row{-1};
    std::optional<formats::gui::Widget> caller{};
    std::string network_map{};
    std::optional<size_t> last_list{};
    int32_t last_x{}, last_y{};
    /// The frame of the last setup list press.
    size_t setup_press{};
    bool in_setup{};
    /// The rules of a battle that no room started: `--terrain`, and a saved skirmish until
    /// its own are read.
    KingdomsMatchSettings skirmish_rules{};
    std::optional<ui::screens_ingame_menus::Binding> binding{};
    ui::screens_ingame_menus::Destination dialog{ui::screens_ingame_menus::Destination::pause};
    std::unique_ptr<ui::screens_loadsave::Chooser> chooser{};
    const ui::screens_loadsave::SaveSession* saves{};
    ui::screens_loadsave::SaveMode pause_mode{};
    /// Why the chosen save was refused, until the player is told. Empty when none was.
    std::string refused_save{};
    bool dragging{};
    /// The clock of a button held on a list's bar.
    ui::gui::panel::HeldPulses held_pulses{};
    std::vector<std::pair<uint8_t, std::string>> playable_sides{};
    /// The maps a network game's host can choose, as its players name them.
    std::vector<std::string> room_maps{};
    /// The unspent part of a wheel turn over the open map or campaign list.
    oa::ui::kit::WheelCarry list_wheel{};
    /// The menu control the gamepad's focus rests on, or none.
    std::optional<pad_menus::Stop> pad_focus{};
    /// The OA layer's buttons over the battle room, as the layer was last told
    /// of them; runtime_calls::setup_buttons gives those that show now. The pad
    /// and Tab reach them after the room's own controls.
    std::vector<pad_menus::Stop> setup_stops{};
    /// The game list behind its address dialog.
    std::optional<present::surface::Frame> lan_background{};

    /// Returns whether the guest is entering a search address.
    [[nodiscard]] bool entering_address() const { return !in_room && lan_background.has_value(); }

    bool in_multiplayer{};
    bool in_room{};
    /// The host's map this guest last looked for among its own.
    std::string room_map{};
    /// The room changed while a message covered it.
    bool room_stale{};
    /// What the room's rows showed when the panel was last drawn.
    std::string room_rows{};
    /// The computer players' names a network room seats, read when its panel first opens.
    std::unique_ptr<ui::screens_skirmish::ComputerNames> computer_names{};
    /// Whom the open message asks the host about putting out, by session id.
    std::optional<uint32_t> asked_player{};
    bool in_war_room{};
    bool war_room_disconnected{};  ///< leaving the battle room leads to a fresh login
    bool war_room_launch_active{}; ///< a War Room launch's battle room is open
    bool launch_opening{};         ///< the launched guest room is still searching

    /// A battle the War Room told this run to launch, copied from the
    /// extension's description while its room opens.
    struct LaunchedBattle {
        bool hosting{};
        std::string session{};
        std::string address{};
        std::string password{};
        std::string mission{};
        std::string player{};
        bool has_overlay{};
        std::array<uint8_t, 4> overlay_ip{};
        std::string game_id{};
        uint32_t area_id{};
        bool reported{}; ///< the service has been told of the battle's start
    };

    /// Listed seats of a launched battle whose simulation already ended.
    /// `finish_clock` is minus one until the match has a local result.
    struct HeldWarRoomScores {
        uint8_t local_seat{};
        uint16_t link_flags{};
        int32_t finish_clock{-1};
        int32_t seat_count{};
        WarRoomScoreSeat seats[war_room_score_seats]{};
    };

    /// Seats handed to the launch's end. The game id stays alive through that call.
    struct WarRoomScoreHandoff {
        std::string game_id{};
        uint32_t area_id{};
        uint8_t local_seat{};
        uint16_t link_flags{};
        int32_t finish_clock{-1};
        int32_t seat_count{};
        WarRoomScoreSeat seats[war_room_score_seats]{};
    };

    std::optional<LaunchedBattle> launch_plan{};
    std::optional<HeldWarRoomScores> launch_scores{};
    /// The battle room's chat lines, the oldest first.
    std::vector<ui::screens_multiplayer::DialogueRow> room_lines{};
    /// The change of the War Room's list of people that the open battle room shows.
    std::optional<uint32_t> people_shown{};
    bool public_chat{}; ///< the battle room includes the gathering's talk
    /// When the first press of the lamp opened its hint.
    std::optional<uint32_t> public_chat_hint{};
    /// How the open room writes a line of talk: the layout's name and words. Empty in the
    /// War Room's battle room, whose layout has no such example.
    std::vector<formats::gui::Widget> talk_row{};
    /// The chat line being typed, kept while a dialog covers the battle room.
    std::string room_typed{};

    /// Returns whether a network battle room is the panel on screen: not a
    /// map dialog over it, the War Room or the battle.
    [[nodiscard]] bool room_open() const {
        return lan != nullptr && in_room && !opponents && !lan_background && !skirmish &&
               !showing_battle && menu != nullptr;
    }

    /// The War Room of the extension that has one; empty without it.
    WarRoomHooks war_room{};
    /// The hooks of the extensions in this run's session; empty in the demo,
    /// which plays without extensions.
    oa::app::ShellExtension shell{};
    oa::app::ShellSession shell_session{};
    std::unique_ptr<LanRoom> lan{};
    /// The room of a network battle whose statistics show. The match's records are its own.
    std::unique_ptr<LanRoom> finished_room{};
    /// The network room's unit slider while the host holds it, or the bar of the
    /// room's chat list with the list. Its controls are the panel's own, so a panel that
    /// opens lets go of it first.
    std::unique_ptr<ui::gui::panel::ScrollBar> slider_held{};
    bool right_pressed{}; ///< the right button went down on a menu's button and is still down
    /// The campaign panels use the same game and clock until the player returns to the menu.
    std::unique_ptr<KingdomsGame> game{};
    std::filesystem::path profiles{};
    uint32_t (*clock_ms)(){oa::platform::tick_ms};
    std::string last_row{};
    uint32_t last_press{};
    uint32_t now{};
    std::unique_ptr<Campaign> story{};
    /// The installed campaigns the book lists beside the game's own.
    oa::app::CampaignPacks campaigns{};
    /// The book campaign_picture was read for, and its picture; none for a book of the game's.
    std::string campaign_picture_of{};
    std::optional<oa::ui::map_previews::Thumbnail> campaign_picture{};
    /// The performance statistics over this run's battles.
    BattleFrameStats frame_stats{services};
    /// Keep the loaded battle alive across shell frames, including the mission briefing.
    std::shared_ptr<LiveBattle> battle{};
    /// Counts every picture of a run with a window, from the menus on.
    PicturePace pace{};
    /// Highest playable page per player and installed book for this session.
    std::map<std::pair<std::string, std::string>, uint32_t> progress{};
    /// Open Annihilation's screens over the game; there from the start.
    std::unique_ptr<OaScreens> oa_screens{};
    /// Photo mode, closed from the start.
    std::unique_ptr<PhotoMode> photo{};
    /// The game's cursor over them, its hotspot at the centre, made at its
    /// first use.
    std::optional<present::surface::Frame> cursor_over{};

    /// The welcome tour over the main menu (runtime_first_run.cpp).
    struct Tour {
        /// What the start says of showing it, but for its own mark. Empty
        /// without a start, and the tour then stays hidden.
        std::optional<oa::ui::first_run::GateFacts> facts{};
        /// Whether it shows or why not, once the menu has settled.
        std::optional<oa::ui::first_run::Hold> hold{};
        std::optional<oa::ui::first_run::Step> told{}; ///< the step last logged
    } tour{};

    menu::MenuFigures hover{};
    menu::Destination destination{menu::Destination::none};
    bool missing_expansion{};
    bool left_command{};
    bool right_command{};
    std::unique_ptr<ui::screens_multiplayer::Screens> opponents{};
    /// The connection screen, kept while a recording the Library opened over
    /// it plays.
    std::unique_ptr<ui::screens_multiplayer::Screens> recordings{};
    /// The recording the Library's Watch started. A relay log is the recording
    /// made of it. Empty while no such recording plays.
    std::filesystem::path watched_file{};
    ui::screens_multiplayer::Session session{};
    /// The address the connection screen is about to search; empty text means the local networks.
    std::optional<std::string> searching{};
    /// When the box that names the searched address may close; unset while none is held open.
    std::optional<uint32_t> search_box_until{};
    /// A game answered, or the search ended, while that box was held open.
    bool search_answered{};
    /// The address searched last. A guest who leaves a room finds its list searched again.
    std::optional<std::string> searched{};
    std::unique_ptr<ui::screens_options::Screen> options_dialog{};
    bool options_installed{};
    bool single_player{};
    bool information{};
    bool hardware_cursor{};
    bool system_pointer{};
    /// The cursor frame cursor_set() gave last: its 1-5-5-5 samples, and the
    /// 32-bit colours the system pointer is made from.
    std::vector<uint16_t> cursor_samples{};
    std::vector<uint32_t> cursor_colours{};
    /// Whether OA_KINGDOMS_POINTER_CURSOR is 1, once read, and the line the
    /// run last wrote about the system pointer under it.
    std::optional<bool> pointer_report{};
    std::string pointer_reported{};
    /// The size the window showed at after its last events.
    ui::screens_options::Size window_size{};
    /// What clicks did, waiting for standard output.
    std::vector<std::string> pending{};
    const MatchFinish* finish{};
    std::unique_ptr<SkirmishMatch> position{};
    std::optional<present::surface::Frame> frozen{};
    std::unique_ptr<MatchEnd> match{};
    /// Result panels opened during this run. A chapter played again opens another.
    uint32_t match_opens{0};
    /// The picture file the background was drawn from.
    std::string background{};
    /// One line for each of the menu's controls: what it is and what of it
    /// is drawn.
    std::vector<std::string> controls{};
    std::string problem{};
    std::size_t frames_drawn{0};
    bool changed{true};
    bool reported{false};
    bool failed{false};
    /// The pack help line already written, so a later frame does not write it again.
    std::string reported_help{};

    /// What the screen reader has already said for this run. A new battle or a
    /// new room replaces it, so the next one starts from what is on screen.
    struct SpokenBattle {
        oa::app::spoken::Memory room{};
        const void* battle{};
        const void* room_at{};
        uint16_t ring{};
        bool ring_seen{};
        std::size_t chats{};
    };

    SpokenBattle spoken{};

    /// Only an uncovered menu publishes its controls to the player.
    [[nodiscard]] bool main_menu_visible() const { return !covered_menu && !behind_dialog; }

    /// Binds the shell to this run, which must outlive the session.
    [[nodiscard]] oa::app::GameHooks game_hooks();

    /// The side this run plays, or null for the side the original game ships.
    ///
    /// app.cpp passes it to every match, preview and map list that used to
    /// play with no profile.
    [[nodiscard]] const oa::data::limits::MapSide* played_side() const;
};

/// The language packs one reading found.
using LoadedPacks = std::vector<std::unique_ptr<oa::app::LoadedLanguagePack>>;

/// Offers the language packs this game can use.
///
/// Each one accepted becomes a language this run can choose. A mod's pack comes
/// before the player's, so its wording wins. A pack that names only Total
/// Annihilation gives the words of Open Annihilation's own screens, in its own
/// fonts, and no text of the game; one without such words is left out. A pack
/// for the game's own fonts with a letter outside their code page is reported
/// and left out.
///
/// @param runtime names the mod's folder and the player's
/// @return the packs, those for this game first
LoadedPacks offer_language_packs(const Runtime& runtime);

/// Puts the fonts of another installed language in effect beside those of the language shown,
/// so that a screen can show its words before the player takes it.
///
/// @param runtime names the mod's folder and the player's
/// @param tag the language; empty leaves the language shown alone
void preview_language_fonts(const Runtime& runtime, std::string_view tag);

/// Binds the interface word, then the packs this run offers.
void show_interface_language(Runtime& runtime);

/// Returns how the window shows the game now. A frame hidden in play is
/// hidden only while the battle itself is on screen.
[[nodiscard]] oa::ui::settings::MenuDisplay window_display(const Runtime& runtime);

/// Binds the multiplayer screen's session services to the runtime's local room.
void bind_lan(Runtime& runtime);

} // namespace oa::kingdoms::app
