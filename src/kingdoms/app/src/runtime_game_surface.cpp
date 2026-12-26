// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Open Annihilation's screens over Kingdoms (runtime_game_surface.hpp): the
// two records the OA layer reaches this game through, the hosts of the
// settings' servers and of the Library, and what the screens ask back.

#include "classic_fonts.hpp"
#include "language_fonts.hpp"
#include "library_offers.hpp"
#include "match_setup.hpp"
#include "package_checks.hpp"
#include "pad_menus.hpp"
#include "runtime_calls.hpp"
#include "runtime_camera.hpp"
#include "screen_keys.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/content/language_cards.hpp"
#include "oa/app/content/library.hpp"
#include "oa/app/content/offers.hpp"
#include "oa/app/content/package_changes.hpp"
#include "oa/app/content/pictures.hpp"
#include "oa/app/content/replay_feed.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/formats/url.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/ui/replay_shelf/share.hpp"
#include "oa/app/package_install/change_worker.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/oamap.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/app/content/room_packages.hpp"
#include "oa/ui/mutator_picker/prompts.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/expansion_entry.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/graphics_packs.hpp"
#include "oa/app/shell/package_session.hpp"
#include "oa/app/shell/settings_services.hpp"
#include "oa/app/shell/web_address.hpp"
#include "oa/app/shell/window_services.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/platform/trash.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/library/update_question.hpp"
#include "oa/ui/library/use_question.hpp"
#include "oa/ui/oa_layer/challenge_screen.hpp"
#include "oa/ui/oa_layer/first_run_screen.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"
#include "oa/ui/oa_layer/key_file_dialog.hpp"
#include "oa/ui/oa_layer/key_services.hpp"
#include "oa/ui/oa_layer/key_use.hpp"
#include "oa/ui/oa_layer/keys_overlay_screen.hpp"
#include "oa/ui/oa_layer/language_notice.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/registry_screen.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"
#include "oa/ui/replay_shelf/export.hpp"
#include "oa/ui/replay_shelf/replay_shelf.hpp"
#include "oa/ui/settings/pages.hpp"
#include "oa/ui/touch_hud.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <thread>

namespace oa::kingdoms::app {

namespace {

namespace content = oa::app::content;
namespace install = oa::app::package_install;
namespace fs = std::filesystem;
namespace mut = oa::data::mutators;
namespace picker = oa::ui::mutator_picker;
using oa::app::MutatorCheck;
using oa::app::CheckKind;
namespace first_run = oa::ui::first_run;
namespace graphics = oa::ui::engine_settings;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace layout = oa::ui::display_layout;
namespace library = oa::ui::library;
namespace oa_layer = oa::ui::oa_layer;
namespace packages = oa::app::content::room;
namespace mp = oa::ui::frontend_multiplayer;
namespace replay_shelf = oa::ui::replay_shelf;
using oa::app::GamePlace;
using oa::app::ScreenInput;
using oa::app::ScreenInputKind;
using oa::app::SettingsStep;
using oa::data::languages::interface_text;
using oa_layer::LayerAnswer;
using Action = game_switch::Action;

constexpr auto pending_entry = "open-annihilation.kingdoms.expansion.enter-once";
constexpr auto switched_folder = "open-annihilation.kingdoms.expansion.switched-folder";
constexpr auto switched_name = "open-annihilation.kingdoms.expansion.switched-name";

/// Accepts a local replay service for unattended runs. No other address
/// can replace Core Prime for a player's password.
std::string local_replay_service() {
    const auto address = oa::platform::environment_value("OA_REPLAY_API");
    if (address) {
        const auto url = oa::formats::url::parse_http_url(*address);
        if (url && url->host == "127.0.0.1" && url->target == "/")
            return oa::formats::url::url_text(*url);
    }
    return {};
}

/// Tells whether the run is one of the game's own checks or a recording,
/// which asks no built-in registry (registry_reached). A run that plays for
/// so many frames, or from a file of input events, is not one.
bool own_check_run(const Runtime& runtime) {
    if (runtime.headless)
        return true;
    return runtime.launch &&
           std::ranges::any_of(runtime.launch->command_words, [](std::string_view word) {
               return word == "--boneyards-replay" || word.starts_with("--check-");
           });
}

/// A recording, check or unattended start never consumes a player's choices.
bool quiet_entry(const Runtime& runtime) {
    if (own_check_run(runtime) || game_switch::switch_hooks().density.unattended)
        return true;
    return runtime.launch && (runtime.launch->frame_limit || !runtime.launch->input_events.empty());
}

/// The layer's name of the Settings screen.
constexpr std::string_view settings_screen_name = "settings";

/// The installed battle menus leave this strip of parchment below
/// Options and above HelpText. The usual settings square is taller.
constexpr int32_t options_bottom = 111 + 56;
constexpr int32_t help_top = 213;

/// The rows of Settings that do nothing in Kingdoms: the battle's panels have
/// one size, its picture has none of the other game's effects, its keys take
/// no helpers, and its texts have their own fonts. A row goes from this list
/// with the work that makes it act, and one that anything in the game or its
/// Library reads does not belong here.
constexpr std::array kLeftOut{
    // Controls
    graphics::Setting::show_keys_on_buttons,
    graphics::Setting::view_past_map_edge,
    graphics::Setting::double_click_selects,
    graphics::Setting::window_edge,
    graphics::Setting::window_edge_stickiness,
    graphics::Setting::focus_lost,
    graphics::Setting::group_keys_centre,
    // Accessibility
    graphics::Setting::colour_vision,
    graphics::Setting::shape_cues,
    graphics::Setting::colour_preview,
    graphics::Setting::speak_chat,
    graphics::Setting::speak_lobby,
    graphics::Setting::speak_ticker,
    graphics::Setting::sticky_modifiers,
    graphics::Setting::hold_to_confirm,
    graphics::Setting::long_press,
    graphics::Setting::slow_keys,
    graphics::Setting::bounce_keys,
    graphics::Setting::order_wheel,
    graphics::Setting::pointer_keys,
    graphics::Setting::double_press,
    graphics::Setting::repeat_delay,
    graphics::Setting::repeat_rate,
    graphics::Setting::drag_threshold,
    // Touch and Controller
    graphics::Setting::touch_drag,
    graphics::Setting::touch_latches,
    graphics::Setting::touch_haptics,
    graphics::Setting::touch_control_size,
    graphics::Setting::pad_scheme,
    graphics::Setting::pad_right_trackpad,
    graphics::Setting::pad_pointer_speed,
    graphics::Setting::pad_acceleration,
    graphics::Setting::pad_glide,
    graphics::Setting::pad_right_stick,
    graphics::Setting::pad_magnetism,
    graphics::Setting::pad_gyro,
    graphics::Setting::pad_gyro_speed,
    graphics::Setting::pad_haptics,
    graphics::Setting::pad_prompts,
    // Graphics
    graphics::Setting::graphics_card,
    graphics::Setting::smooth_motion,
    graphics::Setting::zoomed_out_units,
    graphics::Setting::zoomed_out_after,
    graphics::Setting::lighter_far_units,
    graphics::Setting::new_unit_shadows,
    graphics::Setting::explosion_flash,
    graphics::Setting::fog_of_war,
    graphics::Setting::weapon_lighting,
    graphics::Setting::nanolathe_lighting,
    graphics::Setting::wreck_glow,
    graphics::Setting::heat_distortion,
    graphics::Setting::water_ripples,
    graphics::Setting::coastal_waves,
    graphics::Setting::underwater_shimmer,
    graphics::Setting::naval_reflections,
    // User Interface
    graphics::Setting::hud_scaling,
    graphics::Setting::play_any_game,
    graphics::Setting::cursor_size,
    // Language & Text
    graphics::Setting::modern_fonts,
    graphics::Setting::text_size,
    graphics::Setting::text_outline,
    graphics::Setting::text_shadow,
    graphics::Setting::text_background,
    graphics::Setting::unicode_chat,
    // Replays, Engine Limits and Developer
    graphics::Setting::keep_replays,
    // It opens Total Annihilation's recordings alone.
    graphics::Setting::open_replay_files,
    graphics::Setting::path_search,
    graphics::Setting::skirmish_players,
    graphics::Setting::enhanced_mode,
    graphics::Setting::weapon_types,
    graphics::Setting::sides,
};

/// The run's names of the screens it reports.
constexpr const char* library_id = "oa_library";
constexpr const char* iron_plague_id = "oa_box_iron_plague_missing";
constexpr const char* tour_id = "oa_first_run";

/// The time between two pictures of the tour's pulse, in milliseconds. The
/// step covers the window, so it is not drawn on every frame.
constexpr uint32_t tour_pulse_ms = 33;

/// Returns the screen reader's use as the reader takes it.
///
/// @param chosen the settings
/// @return the preference
oa::platform::screen_reader::Preference reader_preference(const graphics::EngineSettings& chosen) {
    using oa::platform::screen_reader::Preference;
    switch (chosen.screen_reader) {
    case graphics::ScreenReaderMode::on:
        return Preference::on;
    case graphics::ScreenReaderMode::off:
        return Preference::off;
    case graphics::ScreenReaderMode::automatic:
        break;
    }
    return Preference::automatic;
}

/// Copies a frame into the picture the layer draws on.
///
/// @param frame the frame
/// @return the picture, of the frame's size
kit::artless::Surface picture_of(const Frame& frame) {
    kit::artless::Surface picture;
    picture.width = static_cast<uint32_t>(frame.width());
    picture.height = static_cast<uint32_t>(frame.height());
    picture.rgb.resize(std::size_t{3} * picture.width * picture.height);
    auto* target = picture.rgb.data();
    for (int32_t y = 0; y < frame.height(); ++y) {
        const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int32_t x = 0; x < frame.width(); ++x)
            for (const int shift : {10, 5, 0}) {
                const int five = (row[x] >> shift) & 31;
                *target++ = static_cast<uint8_t>((five << 3) | (five >> 2));
            }
    }
    return picture;
}

/// Writes what the layer drew back into a frame. A pixel it left alone keeps
/// its own sample.
///
/// @param before the picture before the layer drew
/// @param drawn the picture after
/// @param[in,out] frame the frame
void take_picture(
    const kit::artless::Surface& before, const kit::artless::Surface& drawn, Frame& frame
) {
    std::size_t at = 0;
    for (int32_t y = 0; y < frame.height(); ++y) {
        auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int32_t x = 0; x < frame.width(); ++x, at += 3) {
            const auto* now = drawn.rgb.data() + at;
            if (!std::equal(now, now + 3, before.rgb.data() + at))
                row[x] = present::palette::pack_opaque(now[0], now[1], now[2]);
        }
    }
}

/// How long a run nobody watches waits for the lists and the downloads.
constexpr std::chrono::seconds offers_wait{20};

/// Returns one of the interface's sentences with a hole filled.
///
/// @param english the sentence, in English
/// @param hole the hole, as {name}
/// @param value what fills it
/// @return the sentence in the language shown
std::string told_with(std::string_view english, std::string_view hole, std::string_view value) {
    std::string line(interface_text(english));
    if (const auto at = line.find(hole); at != std::string::npos)
        line.replace(at, hole.size(), value);
    return line;
}

/// Makes a notice with one button, OK.
///
/// @param title its title
/// @param body what it says
/// @return the notice
kit::Question notice_of(std::string title, std::string body) {
    kit::Question told;
    told.title = std::move(title);
    told.lead = std::move(body);
    told.buttons.push_back({std::string(interface_text("OK")), true, "ok"});
    return told;
}

/// Fills Settings' Updates from the shell's check for a new release.
///
/// @param[in,out] dialog the open dialog
/// @return true when the page shows something else than before
bool paint_updates(graphics::Dialog& dialog) {
    const auto& updates = game_switch::switch_hooks().updates;
    return updates.paint != nullptr && updates.paint(updates.context, dialog);
}

/// Names a package's folder in the Uninstall question.
///
/// @param installed the installed package
/// @return the folder and its parent, as Mods/ridge; the folder alone when it
///     has no parent; the package key when it has no folder
std::string package_folder_label(const library::Installed& installed) {
    const std::string name = oa::platform::path_to_utf8(installed.folder.filename());
    const std::string parent =
        oa::platform::path_to_utf8(installed.folder.parent_path().filename());
    if (name.empty())
        return installed.key;
    return parent.empty() ? name : parent + "/" + name;
}

// Kingdoms lists its packages on the menu thread. Only the checks need a
// worker. Run one at a time and never give the worker the live asset store.
struct PackageChecks {
    oa::base::threads::Thread worker{};
    std::atomic<bool> cancel{};
    std::atomic<bool> finished{};
    std::optional<MutatorCheck> active{};
    std::vector<MutatorCheck> waiting{};
    oa::app::MutatorCheckOutcome outcome{};
    uint64_t generation{};
    content::CheckPackages installed{};
    mut::FolderDigests digests{};
    std::vector<mut::RememberedVerdict> records{};
    bool loaded{};
    std::map<std::string, std::pair<oa::app::BrainVerdictKey, library::Verdict>> brains{};

    /// Joins before any of the job's storage goes away.
    ~PackageChecks() {
        cancel.store(true);
        oa::base::threads::join_thread(worker);
    }

    /// Tests whether an exact copy and choice is already on its way.
    bool pending(const auto& key, auto field) const {
        const auto same = [&](const MutatorCheck& job) { return job.*field == key; };
        return (active && same(*active)) || std::ranges::any_of(waiting, same);
    }

    /// Starts the oldest job, leaving later choices for the next frame.
    void start() {
        if (active || waiting.empty())
            return;
        active = std::move(waiting.front());
        waiting.erase(waiting.begin());
        cancel.store(false);
        finished.store(false);
        if (!oa::base::threads::start_thread(
                worker,
                [](void* context) {
                    auto& checks = *static_cast<PackageChecks*>(context);
                    checks.outcome = content::run_check(*checks.active, checks.cancel);
                    checks.finished.store(true);
                },
                this
            )) {
            // Nothing ran, so nothing is kept and the row can be checked again.
            outcome = {};
            outcome.cancelled = true;
            finished.store(true);
        }
    }

    /// Collects a result on the menu thread and advances the picker feed.
    bool pump(bool playing, const std::filesystem::path& folder) {
        if (playing) {
            cancel.store(true);
            waiting.clear();
        }
        if (!active || !finished.load())
            return false;
        oa::base::threads::join_thread(worker);
        if (!cancel.load() && !outcome.cancelled) {
            if (outcome.key && outcome.record) {
                content::remember_mutator_verdict(folder, *outcome.key, *outcome.record);
                mut::remember_verdict(records, {*outcome.key, *outcome.record});
            }
            if (outcome.brain_key && outcome.brain)
                brains.insert_or_assign(outcome.id, std::pair{*outcome.brain_key, *outcome.brain});
        }
        active.reset();
        ++generation;
        start();
        return true;
    }
};

} // namespace

struct OaScreens::Parts {
    /// A notice or a question of Kingdoms' own on the layer.
    struct Box {
        const oa_layer::LayerScreen* screen{}; ///< the screen
        const char* id{};                      ///< its name in the run's report
    };

    /// What the picture under the layer was last drawn for.
    struct Look {
        const oa_layer::LayerScreen* top{};
        uint64_t revision{};
        GamePlace place{};
        bool modal{};
        bool over_frame{};
        bool operator==(const Look&) const = default;
    };

    Runtime& runtime;
    MenuMarks& marks;
    settings::GameDetails& details;
    graphics::EngineSettings current{}; ///< the settings in effect
    bool kept{};                        ///< OK kept settings in this run
    /// The game's options as Settings opened, which Cancel puts back.
    std::optional<platform::Options> opened_options{};
    /// The stored choice of the performance statistics. The console can show
    /// or hide them for the run alone, and Settings opens with what shows.
    bool stored_stats{};
    /// The preferences the layer keeps its windows' places in, and what of
    /// them the file is known to hold.
    prefs::Values preferences{};
    prefs::Values stored_preferences{};
    settings::KingdomsPages pages{};
    oa_layer::LibraryHost library_host{};
    content::ReplayFeed replay_feed{library_host};
    replay_shelf::Sharing sharing{};
    const std::string replay_service{local_replay_service()};
    std::string watch_id{}; ///< the online card for a pending Watch
    PackageChecks checks{};
    oa::app::MutatorPickerFeed mutator_feed{};
    // The service joins its worker before the cache and its flags go away.
    std::atomic<bool> pause_pictures{};
    std::atomic<bool> reading_pictures{};
    std::unique_ptr<content::PictureCache> pictures{};
    uint64_t pictures_seen{};
    bool queue_installed_pictures{};
    LibraryOffers offers{};
    oa_layer::ChallengeWatch challenges{}; ///< the checks downloads wait for
    /// The mod folder the Library's last Play now chose, empty after Switch
    /// off, in a run that keeps no preferences and so cannot reload with it.
    /// None until either is pressed: the run's own mod is the one in use.
    std::optional<std::filesystem::path> chosen_mod{};
    layout::MatchLayout match_layout{};
    kit::Viewport laid_out_for{};
    bool laid_out_scaled{};
    std::optional<oa::app::SettingsServices> servers{};
    std::vector<Box> boxes{};
    ScreenKeys screen_keys;
    const oa_layer::FirstRunScreen* tour{}; ///< the open welcome tour
    /// The Iron Plague notice, until the run has reported where it stands.
    const oa_layer::LayerScreen* unreported{};
    TourAnswer tour_answer{};
    bool language_dismissed{};      ///< the player closed the notice for this run
    prefs::Values tour_stored{};    ///< the preferences, as the tour last read or wrote them
    std::string wanted_language{};  ///< the pack the player asked for, until it can be shown
    std::string refused_language{}; ///< the pack that could not be brought
    std::string language_refusal{}; ///< why, already looked up
    std::optional<Look> look{};
    bool over_panel{}; ///< Settings opened over a panel of the front end
    bool switching{};

    // A restart carries an entry only for this game. Neither a visit to the
    // other game nor a replay consumes it.
    enum class Entry { idle, asking, files, feed, download, catalogue, package, repair, ready };
    Entry entry_step{};
    oa::app::ExpansionEntryAsk entry_ask{};
    std::optional<content::ListedPackage> offered_package{};
    uint64_t entry_download{};
    int64_t entry_wait{};
    int entry_percent{};
    bool entry_started{};
    bool visited{};
    bool leave_asked{};
    graphics::Page last_page{graphics::Page::controls};
    void advance_entry();
    void check_files(game_switch::EntryAction action);
    void check_release(game_switch::EntryAction action);
    void entry_work(Entry step, const char* id, std::string line, int32_t percent = -1);
    void entry_question(
        const char* id,
        oa::app::EntryQuestionLook look,
        std::function<void()> accept,
        std::function<void()> cancel = {}
    );
    void switch_entry_mod(bool restore);
    void consider_entry_mod();
    /// Refreshes the catalogue and follows the optional package through installation.
    void check_entry_package();
    /// Leaves the player at the connection list with the download's reason.
    ///
    /// @param reason why the package was not installed
    void package_failed(std::string reason);
    bool touch{};  ///< a finger has touched the screen
    bool pad{};    ///< a gamepad has sent input
    bool finger{}; ///< the pointer is a finger now
    bool wants_text{};
    bool pill_focused{};       ///< the keys' focus is on the main menu's update pill
    uint16_t held_modifiers{}; ///< the modifier keys the last event came with
    /// Escape went down while a key editor prompt was open and has not come up.
    bool escape_held_in_editor_prompt{};
    kit::Point menu_pointer{}; ///< where the last pointer event was, on the menu's picture
    float pointer_x{};         ///< where the last pointer event was, as the layer reads it
    float pointer_y{};
    bool field_pressed{}; ///< the battle took a press that is not let go yet
    bool overlay_noted{}; ///< the run has reported that the keys overlay shows
    /// The layout in use, and the generation of the keys it was read for.
    std::optional<std::pair<uint64_t, oa_layer::KeyLayoutShown>> named_layout{};
    /// The recording Watch was pressed on, until the press has been taken.
    std::string watch_asked{};
    std::optional<uint32_t> watch_asked_from{}; ///< the tick that press was to watch from
    bool watched_kept{}; ///< the recording being watched is one the player keeps
    /// The recording to select once the folder has been read, and why it
    /// stopped by itself.
    std::string landing{};
    std::string landing_problem{};
    /// The overviews of the maps the listed recordings name, by the map's
    /// name. A map that cannot be read has an empty one, so it is asked once.
    std::map<std::string, library::MapPicture, std::less<>> map_pictures{};

    /// What the shared install of an opened package asks of this game. Files
    /// opened from the desktop wait for an uncovered main menu.
    struct Installer final : oa::app::PackageHost, oa::app::PackageSession {
        /// Starts with nothing to install.
        ///
        /// @param owner the screens, which outlive it
        explicit Installer(Parts& owner)
            : PackageSession(static_cast<PackageHost&>(*this)), parts(owner) {}

        Parts& parts;
        oa_layer::QuestionScreen* prompt{}; ///< the question that shows; null for none

        void show_prompt(kit::Question made) override;
        void update_prompt(kit::Question made) override;
        void hide_prompt() override;
        void fail_prompt(std::string why) override;
        [[nodiscard]] fs::path packages_folder() const override;
        [[nodiscard]] std::string_view game_id() const override;
        [[nodiscard]] install::PackageOptions
        options_for(const install::PackageKind& kind) const override;
        [[nodiscard]] bool
        plays(const install::PackageKind& kind, const fs::path& folder) const override;
        [[nodiscard]] bool offers_play(const install::PackageKind& kind) const override;
        /// Shows a language pack or a key layout at once, and lists the package.
        void changed(const install::PackageKind& kind, const fs::path& folder) override;
        oa::app::FolderOpening show_folder(const fs::path& folder) override;
        std::string play(const fs::path& folder) override;
        bool restart() override;
    };

    Installer installer{*this};
    /// The kinds of the catalogue's packages installed as the Library was
    /// read, until the run takes them in.
    std::vector<const install::PackageKind*> arrived_kinds{};
    content::PackageArrivals arrivals{}; ///< installs them
    /// The entry that is uninstalled or rolled back while the change waits
    /// for files another program holds; nothing otherwise.
    std::optional<library::PackageChange> changing{};
    install::ChangeWorker roll_back_worker{}; ///< makes Roll back
    fs::path replay_source{};
    fs::path replay_copy{};
    std::unique_ptr<oa_layer::OaLayer> layer{};

    Parts(Runtime& run, MenuMarks& buttons, settings::GameDetails& installed);
    ~Parts();
    Parts(const Parts&) = delete;
    Parts& operator=(const Parts&) = delete;

    /// Returns the parts of a record's context.
    static Parts& of(void* context) { return *static_cast<Parts*>(context); }

    /// Returns the window of a record's context as it stands now.
    static oa::app::LayerWindow window_of(void* context);

    /// Returns the settings' servers of a record's context.
    static oa::app::SettingsServices& servers_of(void* context) { return *of(context).servers; }

    // -- Where the player is
    [[nodiscard]] bool previewing() const;
    [[nodiscard]] GamePlace place() const;

    [[nodiscard]] bool in_match() const { return place() == GamePlace::match; }

    [[nodiscard]] bool game_menu_shown() const;
    [[nodiscard]] bool main_marks_shown() const;
    bool pause();

    // -- Places in the window
    bool lay_out(layout::MatchLayout& laid) const;
    const layout::MatchLayout* laid_out();
    [[nodiscard]] layout::Rect on_canvas(const kit::Rect& frame_rect) const;
    [[nodiscard]] double frame_scale() const;
    [[nodiscard]] ScreenInput input_of(const MenuEvent& event) const;
    [[nodiscard]] uint16_t modifiers_of(const MenuEvent& event) const;

    // -- Settings
    void read_settings();
    void apply_rows(
        const graphics::EngineSettings& before,
        const graphics::EngineSettings& chosen,
        SettingsStep step
    );
    void write_preferences();
    void read_preferences();
    void show_downloads(graphics::Dialog& dialog);
    void keep_downloads(const graphics::Dialog& dialog);
    bool take_page_request(graphics::Dialog& dialog, graphics::DialogAction action);
    void close_settings();
    bool open_settings(bool from_library = false);

    // -- The player's keys
    [[nodiscard]] keys::Contexts key_contexts() const;
    [[nodiscard]] oa_layer::KeyLayoutShown layout_shown();
    void read_layout_choice();
    void reload_keys();
    void show_layout(graphics::Dialog& dialog);
    void change_settings(const graphics::EngineSettings& chosen);
    void set_left_click(bool on);
    [[nodiscard]] oa_layer::KeyEditorHost key_editor_host();

    // -- The keys overlay
    [[nodiscard]] bool overlay_shown() const;
    [[nodiscard]] bool battle_played() const;
    [[nodiscard]] std::string overlay_stamp();
    void toggle_overlay();
    bool take_overlay_key();
    bool take_overlay_pointer(const MenuEvent& event);
    [[nodiscard]] bool covers_frame() const;

    // -- The Library
    [[nodiscard]] oa::app::LibraryFacts library_facts() const;

    /// Identifies the mounted roots, archives, profile and expansions.
    [[nodiscard]] oa::base::sha256::Digest check_mod() const;
    /// Resolves the shown list, reads its verdict and optionally requests a fresh check.
    library::Verdict mutator_verdict(
        const oa::data::mutator_library::Listing& listing,
        std::string_view id,
        std::span<const picker::Chosen> on,
        const oa::base::sha256::Digest& mod,
        bool start,
        const picker::Chosen* changed = nullptr
    );
    /// Reads or requests a verdict for the installed brain and current profile.
    library::Verdict brain_verdict(const library::Installed& row, bool start);
    /// Lists the room's mutators with verdicts for the choices the player sees.
    picker::Inputs mutator_inputs();

    /// Collects files from another start and advances the current install.
    void pump_files();
    /// Shows a language pack or a key layout that was put in place.
    ///
    /// @param kind the package's kind
    /// @return false for a kind that changes nothing the run shows
    bool take_in(const install::PackageKind& kind);
    void read_library();
    LayerAnswer perform(const library::ScreenResult& result);
    /// Does what the Library's Play now or confirmed Switch off asks, and
    /// tells in a notice why it could not.
    ///
    /// @param action Play now or Switch off
    /// @param id the mod
    void ask_switch(library::Action action, const library::EntryId& id);
    /// Changes the mod and reloads the game with it.
    ///
    /// @param action Play now or Switch off
    /// @param id the mod
    /// @return why the mod was not changed, looked up; empty when nothing refused
    [[nodiscard]] std::string switch_mod(library::Action action, const library::EntryId& id);
    /// Keeps the default computer player, erasing the choice for the built-in one.
    void keep_brain(std::string_view id);
    void use_layout();
    [[nodiscard]] library::KeyMoves layout_moves(std::string_view from, std::string_view to);
    void ask_uninstall(const library::EntryId& entry);
    void uninstall(const library::EntryId& entry);
    /// Shows what an Uninstall did.
    ///
    /// @param entry the entry
    /// @param done what became of it
    void
    show_uninstalled(const library::EntryId& entry, const game_switch::PackageActionResult& done);
    /// Restores the version a package keeps, once the player has confirmed.
    ///
    /// @param entry the entry
    /// @param row its installed copy, as the question named it
    void roll_back(const library::EntryId& entry, const library::Installed& row);
    /// Takes in the changes to packages that waited and have ended. A battle
    /// with no Library over it hears of them once it is over.
    void pump_changes();

    // -- What the registries offer the Library
    void start_offers();

    /// One visit to a network room. Downloads continue in the Library on leaving.
    struct RoomOffers {
        std::optional<oa::app::MapPacks> maps{};
        std::optional<mp::HostPack> pack{};
        mp::GetMap map_state{};
        uint64_t download{};
        std::string problem{};
        std::vector<packages::TrackedFetch> tracks{};
        std::vector<mp::HostMutatorFetch> rows{};
        bool asked{};
        bool retry{};
        bool adding{};
        bool refresh_asked{};
    } room{};

    /// Fills the room's download buttons and the lines explaining readiness.
    void setup_offers(oa::app::SetupShown& shown);
    /// Fetches the release behind the named button, checking the current catalogue.
    void get_room_package(std::string_view control);
    /// Offers a retry once per failed request, after the layer has laid out the room.
    void offer_retry();

    /// Shares pictures with the registry and mirror questions.
    [[nodiscard]] oa_layer::RegistryHost registry_host();
    void refresh_offers();
    void pump_offers();
    bool act_on_offers(const library::ScreenResult& result);
    bool download(const library::EntryId& entry, content::DownloadReason reason);
    void ask_get_with(const library::Entry& entry);
    void update(const library::EntryId& entry, bool answered);
    void ask_updates(const library::UpdateQuestion& asked, std::vector<library::EntryId> entries);
    void show_challenge();
    std::optional<uint64_t> queue_download(
        std::string_view registry,
        std::string_view key,
        content::DownloadReason reason,
        std::string& why
    );

    // -- The language notice and the welcome's language step
    /// Offers English or a download once the main menu is free.
    void tell_missing_language();
    [[nodiscard]] std::string_view check_registry() const;
    bool fill_languages(first_run::Session& session);
    void follow_wanted_language(const content::LanguageCardFacts& facts);
    void ask_language(first_run::Session& session, const first_run::Outcome& outcome);
    void get_language(const std::string& tag);

    // -- The Library's recordings
    [[nodiscard]] std::filesystem::path recordings_root() const;
    [[nodiscard]] replay_shelf::Source recordings();
    /// Supplies the download service and the pending Watch for this frame.
    [[nodiscard]] content::ReplayAccess replay_access();
    /// Fills the online list and account alongside the folder's rows.
    void offer_recordings(library::ReplayInputs& shown);
    [[nodiscard]] replay_shelf::ExportGame exporting();
    void step_export();
    void show_recordings();
    void pump_map_pictures(const kit::DisplayList& list);
    void scan_recordings();
    bool pump_recordings();
    void land_on_watched();
    void choose_recording();
    /// Copies a recording from the picker or desktop into the Library.
    /// @param path the readable recording
    void import_recording(const fs::path& path);
    void take_recording();
    void show_imported(const oa::data::replays::ImportResult& result);
    bool act_on_recordings(const library::ScreenResult& result);
    void ask_delete(const std::vector<std::string>& paths);
    void watch(const std::string& path, std::optional<uint32_t> from);
    void left_recording(const std::filesystem::path& watched, const WatchedPlace& place);
    bool open_recordings(const std::filesystem::path& watched, std::string problem);

    // -- A new release
    /// Returns where the game stands, for the shell's windows about a release.
    [[nodiscard]] game_switch::UpdateScene update_scene();
    /// Tells whether the update pill stands on the main menu, which goes on
    /// under it: the window then draws the layer though nothing covers the menu.
    [[nodiscard]] bool pill_shown() const;
    /// Moves the keys' focus between the main menu's buttons and its update
    /// pill, which stands after them, and presses the pill.
    ///
    /// @param key the key
    /// @return true when the pill took it
    bool take_pill_key(kit::Key key);

    // -- Notices and questions
    /// Places a question above the menu and remembers it until it closes.
    /// @param asked the question and its choices
    /// @param id the name of the box
    /// @param host how answers and dismissal are handled
    /// @return the question while it stays on the layer
    oa_layer::QuestionScreen*
    push_question(kit::Question asked, const char* id, oa_layer::QuestionScreen::Host host);
    void show(kit::Question asked, const char* id, std::function<void(int32_t)> answered);

    void show_failure(kit::Question told) { show(std::move(told), library_id, {}); }

    void ask_switch();
    /// Reports where the Iron Plague notice stands, and what it shows.
    void report_notice(const oa_layer::LayerScreen& shown);
    [[nodiscard]] const char* box_id(const oa_layer::LayerScreen* screen) const;

    // -- What the screens ask of the game
    void act(Action action);
    void follow_requests();
    oa::app::FolderOpening open_folder(const std::filesystem::path& folder) const;
    void show_player_folder(const char* name) const;
    void choose_folder(game_switch::GameShown game);
    /// Shows the focused mark. A menu key can leave the marks altogether.
    void mark_focus(bool choose_first = true);

    [[nodiscard]] oa::app::GameSurface game_surface();
    [[nodiscard]] oa::app::EngineServices engine_services();
    [[nodiscard]] oa::app::SettingsHost settings_host();
    void host_library();
};

// ---------------------------------------------------------------------------------------------
// Where the player is

bool OaScreens::Parts::previewing() const {
    return runtime.covered_menu && marks.in_battle() && !runtime.in_setup &&
           !runtime.in_multiplayer;
}

GamePlace OaScreens::Parts::place() const {
    if (runtime.showing_battle || runtime.paused || previewing())
        return GamePlace::match;
    if (over_panel)
        return GamePlace::main_menu;
    const bool uncovered = marks.menu().kingdoms_main_menu && main_buttons_visible(runtime) &&
                           !runtime.options_dialog && !runtime.match && !runtime.story &&
                           runtime.destination == menu::Destination::none;
    return uncovered ? GamePlace::main_menu : GamePlace::front_end;
}

bool OaScreens::Parts::game_menu_shown() const {
    if (runtime.showing_battle)
        return runtime.battle && battle_menu_open(*runtime.battle);
    // Leaving the battle is a question of its own, not a menu of it.
    if (runtime.paused)
        return runtime.playback_menu ||
               (runtime.launch != nullptr && runtime.launch->live_menus && marks.in_battle());
    return previewing();
}

bool OaScreens::Parts::main_marks_shown() const {
    return place() == GamePlace::main_menu && !over_panel;
}

bool OaScreens::Parts::pause() {
    if (!runtime.showing_battle || !runtime.battle)
        return false;
    if (!battle_menu_open(*runtime.battle)) {
        // The command every way to the menu gives, whatever key opens it.
        MenuEvent open;
        open.kind = MenuEvent::Kind::battle_menu;
        open.x = runtime.battle_x;
        open.y = runtime.battle_y;
        (void)take_menu_input(runtime, open);
    }
    return game_menu_shown();
}

// ---------------------------------------------------------------------------------------------
// Places in the window

bool OaScreens::Parts::lay_out(layout::MatchLayout& laid) const {
    kit::Viewport canvas;
    if (runtime.window) {
        canvas = runtime.window->canvas();
    } else {
        const auto& frame = runtime.showing_battle ? runtime.frame : runtime.composed;
        canvas.width = frame ? frame->width() : runtime.screen.width;
        canvas.height = frame ? frame->height() : runtime.screen.height;
    }
    if (canvas.width <= 0 || canvas.height <= 0)
        return false;
    // Kingdoms' panels stand inside its own frame at one size, so no column is
    // kept clear, and HUD scaling, the other game's row, does not size the
    // screens over a battle.
    laid = layout::make_match_layout(canvas.width, canvas.height, layout::kMaxChromeScale);
    laid.left = 0;
    laid.px_per_point = canvas.density;
    if (touch)
        laid.safe = {canvas.safe.left, canvas.safe.top, canvas.safe.right, canvas.safe.bottom};
    return true;
}

const layout::MatchLayout* OaScreens::Parts::laid_out() {
    return in_match() && lay_out(match_layout) ? &match_layout : nullptr;
}

double OaScreens::Parts::frame_scale() const {
    if (!runtime.window)
        return 1.0;
    const auto shown = runtime.window->presented();
    return shown.frame_width > 0 ? static_cast<double>(shown.width) / shown.frame_width : 1.0;
}

layout::Rect OaScreens::Parts::on_canvas(const kit::Rect& frame_rect) const {
    if (frame_rect.width <= 0 || frame_rect.height <= 0)
        return {};
    if (!runtime.window)
        return {frame_rect.x, frame_rect.y, frame_rect.width, frame_rect.height};
    const auto shown = runtime.window->presented();
    const double scale = frame_scale();
    const auto pixels = [scale](double length) {
        return static_cast<int32_t>(std::lround(length * scale));
    };
    return {
        static_cast<int32_t>(std::lround(shown.x)) + pixels(frame_rect.x),
        static_cast<int32_t>(std::lround(shown.y)) + pixels(frame_rect.y),
        pixels(frame_rect.width),
        pixels(frame_rect.height)
    };
}

uint16_t OaScreens::Parts::modifiers_of(const MenuEvent& event) const {
    // An event says that Control or Command was held, and not which.
    constexpr int32_t control = 0x199;
    const bool command =
        (runtime.left_command || runtime.right_command) && !runtime.keyboard.held(control);
    return static_cast<uint16_t>(
        (event.shift ? SDL_KMOD_LSHIFT : 0) | (event.system ? SDL_KMOD_LALT : 0) |
        (event.primary ? (command ? SDL_KMOD_LGUI : SDL_KMOD_LCTRL) : 0)
    );
}

ScreenInput OaScreens::Parts::input_of(const MenuEvent& event) const {
    ScreenInput input;
    switch (event.kind) {
    case MenuEvent::Kind::key:
        input.kind = ScreenInputKind::key_down;
        break;
    case MenuEvent::Kind::key_up:
        input.kind = ScreenInputKind::key_up;
        break;
    case MenuEvent::Kind::text:
        input.kind = ScreenInputKind::text;
        input.text = event.text.c_str();
        break;
    case MenuEvent::Kind::wheel:
        input.kind = ScreenInputKind::wheel;
        input.wheel_y = event.notches;
        break;
    case MenuEvent::Kind::press:
        input.kind = ScreenInputKind::pointer_down;
        break;
    case MenuEvent::Kind::release:
        input.kind = ScreenInputKind::pointer_up;
        break;
    default:
        input.kind = ScreenInputKind::pointer_move;
        break;
    }
    input.key = static_cast<uint32_t>(event.key);
    input.modifiers = modifiers_of(event);
    if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release)
        input.button = static_cast<uint8_t>(
            event.right    ? SDL_BUTTON_RIGHT
            : event.middle ? SDL_BUTTON_MIDDLE
                           : SDL_BUTTON_LEFT
        );
    input.clicks = event.clicks;
    input.x = static_cast<float>(event.x);
    input.y = static_cast<float>(event.y);
    // A press the system's reader makes names a point of the frame alone.
    const bool in_window = event.window_x != 0 || event.window_y != 0;
    if (!runtime.window || !in_window)
        return input;
    // The middle of the window's pixel, so that rounding back stays in it.
    const float x = static_cast<float>(event.window_x) + 0.5F;
    const float y = static_cast<float>(event.window_y) + 0.5F;
    const auto shown = runtime.window->presented();
    if (in_match()) {
        input.x = x;
        input.y = y;
    } else if (shown.width > 0.0F && shown.height > 0.0F) {
        input.x = (x - shown.x) * static_cast<float>(shown.frame_width) / shown.width;
        input.y = (y - shown.y) * static_cast<float>(shown.frame_height) / shown.height;
    }
    return input;
}

// ---------------------------------------------------------------------------------------------
// Settings

void OaScreens::Parts::read_settings() {
    // The windows' places, and what else the layer reads by its keys.
    read_preferences();
    const auto& hooks = game_switch::switch_hooks();
    const auto request = game_switch::current_request();
    // A session without a profile or a shell keeps its accepted choices here.
    if (kept && hooks.accept_settings == nullptr)
        return;
    if (hooks.settings != nullptr || request.profile != nullptr)
        current =
            settings::active_settings(hooks, request.profile, {.units_per_player = unit_limits});
}

void OaScreens::Parts::apply_rows(
    const graphics::EngineSettings& /*before*/,
    const graphics::EngineSettings& chosen,
    SettingsStep step
) {
    if (step == SettingsStep::opened)
        opened_options = runtime.options;
    if (step == SettingsStep::opened || step == SettingsStep::closing)
        return;
    set_game_options(runtime.options, chosen);
    // The effects slider turns a muted profile's sound on as it is raised.
    // Cancel puts the switch and its level back too.
    if (step == SettingsStep::put_back && opened_options) {
        const bool spoken = runtime.options.language() != opened_options->language();
        runtime.options = *opened_options;
        if (spoken)
            follow_interface_language(runtime);
    }
    runtime.hardware_cursor = chosen.hardware_cursor;
    apply_stats_settings(runtime.frame_stats, chosen);
    oa::platform::screen_reader::set_preference(reader_preference(chosen));
    if (runtime.sound)
        runtime.sound->apply(runtime.options);
    if (runtime.battle)
        set_battle_order_button(*runtime.battle, chosen.left_click_orders);
    if (step == SettingsStep::kept) {
        runtime.touch_left = chosen.touch_left_handed;
        runtime.pad_left = chosen.pad_left_handed;
        runtime.touch_hold_ms = chosen.touch_hold_ms;
        runtime.touch_drag = chosen.touch_drag;
        kept = true;
    }
    if (step == SettingsStep::kept || step == SettingsStep::put_back)
        opened_options.reset();
}

void OaScreens::Parts::write_preferences() {
    const auto request = game_switch::current_request();
    if (request.profile == nullptr)
        return;
    // Other parts of the shell write the same file, so only what the layer
    // changed goes into it.
    auto file = prefs::load(*request.profile);
    for (const auto& [key, value] : preferences)
        if (const auto was = stored_preferences.find(key);
            was == stored_preferences.end() || was->second != value)
            file[key] = value;
    for (const auto& [key, value] : stored_preferences)
        if (!preferences.contains(key))
            file.erase(key);
    prefs::save(*request.profile, file);
    stored_preferences = preferences;
}

void OaScreens::Parts::read_preferences() {
    const auto request = game_switch::current_request();
    if (request.profile == nullptr)
        return;
    // The Mods row's choice is never in the file.
    const std::string row(settings::mods_row_key);
    const auto mod = preferences.find(row);
    auto file = prefs::load(*request.profile);
    if (mod != preferences.end())
        file[row] = mod->second;
    preferences = stored_preferences = std::move(file);
}

void OaScreens::Parts::show_downloads(graphics::Dialog& dialog) {
    const auto request = game_switch::current_request();
    if (!offers.running() || request.profile == nullptr)
        return;
    auto& session = offers.session();
    graphics::set_downloads_offer(
        dialog,
        content::downloads_offer_of(
            prefs::load(*request.profile),
            session.service().snapshot(),
            offers.downloads_folder(),
            session.downloads().busy()
        )
    );
}

void OaScreens::Parts::keep_downloads(const graphics::Dialog& dialog) {
    const auto request = game_switch::current_request();
    const bool moved = !std::ranges::equal(
        dialog.install_id_chosen,
        dialog.install_id_opened,
        {},
        &graphics::InstallIdChoice::on,
        &graphics::InstallIdChoice::on
    );
    if (!moved || !offers.running() || request.profile == nullptr)
        return;
    auto values = prefs::load(*request.profile);
    content::store_install_switches(values, dialog.install_id_opened, dialog.install_id_chosen);
    prefs::save(*request.profile, values);
    content::tell_install_switches(
        offers.session().downloads(), dialog.install_id_opened, dialog.install_id_chosen
    );
}

bool OaScreens::Parts::take_page_request(graphics::Dialog& dialog, graphics::DialogAction action) {
    const auto& files = game_switch::switch_hooks().game_content;
    switch (action) {
    case graphics::DialogAction::check_content:
    case graphics::DialogAction::copy_content_again:
    case graphics::DialogAction::cancel_content_copy:
        if (files.take != nullptr)
            files.take(files.context, dialog, action);
        return true;
    case graphics::DialogAction::open_content_folder: {
        const auto* player = game_switch::current_request().files;
        if (player == nullptr)
            return true;
        const auto opening = open_folder(
            oa::platform::preferences::game_files_folder(
                *player, oa::platform::preferences::GameScope::kingdoms
            )
        );
        std::ignore = graphics::set_folder_notice(dialog, opening.opened ? "" : opening.reason);
        return true;
    }
    case graphics::DialogAction::remove_stray_archive: {
        const auto pressed = static_cast<std::size_t>(std::exchange(dialog.stray_pressed, -1));
        if (files.ask_stray == nullptr || pressed >= dialog.game_content_strays.size())
            return true;
        const auto stray = dialog.game_content_strays[pressed];
        auto asked = files.ask_stray(files.context, stray);
        const auto remove = asked.primary_button;
        show(std::move(asked), nullptr, [this, stray, remove](int32_t button) {
            const auto& hooks = game_switch::switch_hooks().game_content;
            if (button == remove && hooks.remove_stray != nullptr)
                hooks.remove_stray(hooks.context, layer->settings_dialog(), stray);
        });
        return true;
    }
    case graphics::DialogAction::check_updates:
    case graphics::DialogAction::open_release:
    case graphics::DialogAction::update_action:
    case graphics::DialogAction::restart_update:
    case graphics::DialogAction::retry_update:
    case graphics::DialogAction::roll_back:
        if (const auto& updates = game_switch::switch_hooks().updates; updates.take != nullptr)
            updates.take(updates.context, dialog, action);
        return true;
    case graphics::DialogAction::empty_downloads:
        // Files a download is using stay, and Cancel does not bring one back.
        if (offers.running())
            std::ignore = content::empty_downloads(
                offers.downloads_folder(), offers.session().downloads().files_in_use()
            );
        show_downloads(dialog);
        return true;
    case graphics::DialogAction::reset_install_id: {
        // A new ID is stored at once. Cancel does not put the old one back.
        const auto request = game_switch::current_request();
        if (!offers.running() || request.profile == nullptr)
            return true;
        const std::string registry = dialog.install_id_registry;
        auto values = prefs::load(*request.profile);
        if (!content::reset_install_id(values, registry))
            return true;
        prefs::save(*request.profile, values);
        if (const auto made = content::read_install_id(values, registry);
            made.state == content::InstallIdState::on)
            offers.session().downloads().set_install_id(registry, made.text);
        show_downloads(dialog);
        return true;
    }
    default:
        return false;
    }
}

game_switch::UpdateScene OaScreens::Parts::update_scene() {
    const bool at_menu = main_marks_shown();
    // Confirm a newly installed version at the menu, but let the visit it
    // carried go first, before the ordinary release notes can take focus.
    const bool resuming =
        !entry_started && preferences.contains(pending_entry) && !quiet_entry(runtime);
    return {
        .layer = layer.get(),
        .main_menu = static_cast<oa::app::ScreenId>(GamePlace::main_menu),
        .at_menu = at_menu,
        .settled = at_menu && !resuming && !layer->modal_shown(false) &&
                   layer->find(settings_screen_name) == nullptr,
        .in_match = in_match(),
        // A run without a window opens nothing on the system.
        .opens_pages = runtime.window && oa::app::web_address_available(),
        .game = this,
        .open_page = [](
                         void*, const std::string& address
                     ) { (void)oa::app::open_web_address(address.c_str()); },
        .open_folder = [](
                           void* context, const std::filesystem::path& folder
                       ) { (void)of(context).open_folder(folder); }
    };
}

bool OaScreens::Parts::pill_shown() const {
    return main_marks_shown() && layer->find(kit::update_pill_word) != nullptr;
}

bool OaScreens::Parts::take_pill_key(kit::Key key) {
    const auto& updates = game_switch::switch_hooks().updates;
    if (updates.focus_pill == nullptr || updates.press_pill == nullptr || !main_marks_shown())
        return false;
    const bool on_pill =
        std::exchange(pill_focused, false) && updates.focus_pill(updates.context, true);
    const bool forward = key == kit::Key::right || key == kit::Key::down || key == kit::Key::tab;
    const bool backward = key == kit::Key::left || key == kit::Key::up || key == kit::Key::back_tab;
    if (on_pill) {
        if (key == kit::Key::enter || key == kit::Key::space) {
            pill_focused = true;
            updates.press_pill(updates.context);
            return true;
        }
        (void)updates.focus_pill(updates.context, false);
        // The buttons take the key as when none of them has the focus: the
        // way on is their first, and the way back their last.
        return key == kit::Key::escape;
    }
    // The pill follows Settings, and goes before the Library.
    if (!(forward && marks.focused(Action::open_settings)) &&
        !(backward && marks.focused(Action::open_library)))
        return false;
    if (!updates.focus_pill(updates.context, true))
        return false;
    pill_focused = true;
    marks.leave();
    mark_focus();
    return true;
}

void OaScreens::Parts::close_settings() {
    if (const auto* open = layer->find(settings_screen_name))
        layer->close(open);
}

bool OaScreens::Parts::open_settings(bool from_library) {
    if (from_library && layer->find(settings_screen_name)) {
        layer->return_to(settings_screen_name);
        return true;
    }
    if ((!from_library && layer->modal_shown(in_match())) || layer->screen_fonts() == nullptr)
        return false;
    if (in_match()) {
        // The battle menu has its keys back once Settings closes.
        marks.leave();
        layer->open_settings_in_match();
    } else {
        over_panel = place() != GamePlace::main_menu;
        std::ignore = layer->make_settings_dialog(graphics::DialogKind::engine);
        layer->push_settings(false);
    }
    return layer->find(settings_screen_name) != nullptr;
}

oa::app::SettingsHost OaScreens::Parts::settings_host() {
    oa::app::SettingsHost host{};
    host.context = this;
    host.last_page = [](void* context) { return &of(context).last_page; };
    host.settings = [](void* context) { return &of(context).current; };
    // The shell stores what OK keeps (keep_rows below), so the servers are
    // given no preferences of their own.
    host.inputs = [](void*) { return graphics::Inputs{.units_per_player = unit_limits}; };
    host.engine = [](void* context) { return of(context).engine_services(); };
    host.game = [](void* context) { return of(context).game_surface(); };
    // The installed Options store the game's own rows without this dialog.
    host.take_live = [](void* context, graphics::EngineSettings&) {
        Parts& parts = of(context);
        parts.read_settings();
        parts.stored_stats = parts.current.frame_stats;
    };
    host.frame_stats_shown = [](void* context) {
        const auto& stats = of(context).runtime.frame_stats;
        return stats.settings_read ? stats.shown : of(context).stored_stats;
    };
    host.version = [](void*) { return std::string_view("v" OA_ENGINE_VERSION); };
    host.acceleration = [](void* context) {
        const Runtime& runtime = of(context).runtime;
        return runtime.window ? runtime.window->acceleration(
                                    runtime.ground.renderer().value_or(graphics::Renderer::software)
                                )
                              : graphics::AccelerationStatus{};
    };
    host.system_language = [](void*) { return game_switch::switch_hooks().system_language; };
    host.touch = [](void* context) {
        return of(context).touch || game_switch::current_request().phone;
    };
    host.controller = [](void* context) { return of(context).pad; };
    host.screen_sizes = [](void* context,
                           std::vector<graphics::ScreenSize>& offered,
                           std::optional<graphics::ScreenSize>& shown) {
        const Runtime& runtime = of(context).runtime;
        if (runtime.window) {
            offered = runtime.window->offered_sizes();
            if (!runtime.window->full_screen())
                shown = setting_size(runtime.window->size());
        } else {
            offered.assign(graphics::screen_sizes.begin(), graphics::screen_sizes.end());
        }
        // The dialog puts Desktop first itself.
        std::erase(offered, graphics::desktop_screen_size);
    };
    host.renderer_host = [](void* context) -> oa::app::RendererHost* {
        const auto* shell =
            of(context).runtime.window ? of(context).runtime.window->shell() : nullptr;
        return shell != nullptr ? shell->host() : nullptr;
    };
    host.fill_rows = [](void* context, graphics::Dialog& dialog) {
        const Runtime& runtime = of(context).runtime;
        // Its Software and Hardware 2D draw no unit finer than the game did.
        dialog.smoothed_on_card_only = true;
        // The packs the battle's picture binds: those that list Kingdoms, in
        // the demo too (bind_model_replacements).
        dialog.graphics_packs =
            oa::app::graphics_pack_rows(packages_folder(runtime), oa::platform::kingdoms().id);
        if (const auto* files = game_switch::current_request().files; files != nullptr)
            dialog.user_folder = oa::platform::path_to_utf8(*files / "Kingdoms");
        const auto& content = game_switch::switch_hooks().game_content;
        if (content.fill != nullptr)
            content.fill(content.context, dialog);
        std::ignore = paint_updates(dialog);
        // Opening Settings starts the registries, whose install IDs it lists.
        of(context).start_offers();
        of(context).show_downloads(dialog);
    };
    host.refresh_rows = [](void*, graphics::Dialog& dialog) {
        const auto& content = game_switch::switch_hooks().game_content;
        const bool moved = content.refresh != nullptr && content.refresh(content.context, dialog);
        return paint_updates(dialog) || moved;
    };
    host.follow_change = [](void*, graphics::Dialog& dialog) {
        std::ignore = paint_updates(dialog);
    };
    host.end_work = [](void*) {
        const auto& content = game_switch::switch_hooks().game_content;
        if (content.finish != nullptr)
            content.finish(content.context);
    };
    host.openers_follow_ok = [](void* context) {
        // A check, and any other run nobody plays, leaves every opener as it is.
        const auto* launch = of(context).runtime.launch;
        if (launch == nullptr)
            return false;
        const auto facts = tour_facts(*launch);
        return !facts.headless_check && !facts.preferences_file && !facts.unattended;
    };
    host.fill_key_layout = [](void* context, graphics::Dialog& dialog) {
        auto& parts = of(context);
        const auto& runtime = parts.runtime;
        dialog.played_mod_id = played_mod(runtime);
        if (!dialog.played_mod_id.empty()) {
            dialog.played_mod = runtime.profile && !runtime.profile->name.empty()
                                    ? runtime.profile->name
                                    : dialog.played_mod_id;
            oa_layer::fill_mod_layouts(
                dialog, parts.current, keys_folder(runtime), parts.preferences
            );
        }
        parts.show_layout(dialog);
    };
    host.apply_key_layout = [](void* context, graphics::Dialog& dialog) {
        auto& parts = of(context);
        if (oa_layer::change_mod_layout(dialog, parts.preferences)) {
            parts.write_preferences();
            parts.reload_keys();
            parts.show_layout(dialog);
        }
    };
    host.take_request = [](void* context, graphics::Dialog& dialog, graphics::DialogAction action) {
        if (of(context).take_page_request(dialog, action))
            return;
        // Every other button's work is of a row Kingdoms does not show.
        if (action != graphics::DialogAction::edit_keys)
            return;
        std::optional<oa::ui::key_editor::Filter> filter;
        if (dialog.edit_keys_filter == graphics::KeyEditorFilter::latchable)
            filter = oa::ui::key_editor::Filter::latchable;
        // The editor covers Settings, which stays open under it.
        (void)oa_layer::open_key_editor(of(context).key_editor_host(), true, filter, {});
    };
    host.keep_rows = [](void* context,
                        graphics::Dialog& dialog,
                        const graphics::EngineSettings& chosen,
                        oa::app::KeepMoment moment) {
        const auto& hooks = game_switch::switch_hooks();
        if (moment == oa::app::KeepMoment::after_save && hooks.accept_settings != nullptr) {
            // What the console showed or hid for the run stays the run's alone.
            auto stored = chosen;
            if (!dialog.restored && chosen.frame_stats == dialog.opened.frame_stats)
                stored.frame_stats = of(context).stored_stats;
            hooks.accept_settings(hooks.context, stored, dialog.restored);
            show_command_language(of(context).runtime);
            of(context).keep_downloads(dialog);
            if (hooks.updates.keep != nullptr)
                hooks.updates.keep(hooks.updates.context, dialog);
            // What OK stored of the settings the layer reads by their keys.
            of(context).read_preferences();
        }
        if (moment == oa::app::KeepMoment::after_save && dialog.welcome_again)
            of(context).tour_answer.again = true;
    };
    host.apply_screen_size = [](void* context, graphics::ScreenSize size) {
        apply_screen_choice(&of(context).runtime, size);
    };
    host.open_folder = [](void* context, const std::filesystem::path& folder) {
        return of(context).open_folder(folder);
    };
    host.apply_render_tier = [](void* context,
                                graphics::Renderer renderer,
                                graphics::HardwareAcceleration acceleration) {
        apply_render_tier(&of(context).runtime, renderer, acceleration);
    };
    return host;
}

// ---------------------------------------------------------------------------------------------
// The two records

oa::app::GameSurface OaScreens::Parts::game_surface() {
    oa::app::GameSurface game{};
    game.context = this;
    game.place = [](void* context) { return of(context).place(); };
    game.screen = [](void* context) { return static_cast<oa::app::ScreenId>(of(context).place()); };
    game.automation_controls = [](void* context,
                                  std::vector<oa::app::AutomationControl>& controls) {
        of(context).runtime.oa_screens->list_controls(controls);
    };
    game.screen_name = [](void* context) { return of(context).marks.name(); };
    game.match_loaded = [](void* context) {
        const Parts& parts = of(context);
        return parts.in_match() && (!parts.runtime.showing_battle || parts.runtime.battle);
    };
    game.match_running = [](void* context) {
        const Parts& parts = of(context);
        // A local battle holds still under its own menu; a network battle
        // goes on under it.
        return parts.in_match() && (!parts.game_menu_shown() || parts.runtime.in_room);
    };
    game.game_menu_shown = [](void* context) { return of(context).game_menu_shown(); };
    game.game_modal_shown = [](void* context) {
        const Runtime& runtime = of(context).runtime;
        return runtime.requester && runtime.behind_dialog;
    };
    game.pause = [](void* context) { return of(context).pause(); };
    game.front_picture_size = [](void* context) {
        const Runtime& runtime = of(context).runtime;
        return oa::app::FrontPictureSize{runtime.screen.width, runtime.screen.height};
    };
    game.front_buttons_shown = [](void* context) { return of(context).main_marks_shown(); };
    game.front_button_places = [](void* context) {
        const MenuMarks& marks = of(context).marks;
        return oa::app::FrontButtonPlaces{
            marks.place(Action::open_library), marks.place(Action::open_settings)
        };
    };
    game.match_layout = [](void* context) { return of(context).laid_out(); };
    game.next_match_layout = [](void* context, layout::MatchLayout& laid) {
        return of(context).lay_out(laid);
    };
    game.overlay_area = [](void* context) {
        const Parts& parts = of(context);
        const auto& frame = parts.runtime.frame;
        if (!frame)
            return layout::Rect{};
        // The line a message is typed on lies along the bottom edge.
        const auto& battle = parts.runtime.battle;
        const int32_t line = battle ? battle_console_height(*battle) : 0;
        return parts.on_canvas({0, 0, frame->width(), std::max(0, frame->height() - line)});
    };
    game.battlefield_text = [](void* context) {
        oa::app::BattlefieldText text;
        text.scale = std::max(1, static_cast<int32_t>(std::lround(of(context).frame_scale())));
        return text;
    };
    game.match_button_place = [](void* context, bool /*fit_safe_area*/) {
        const Parts& parts = of(context);
        // An exit panel has no such button, and a dialog of the game covers it.
        if (parts.runtime.chooser || parts.runtime.options_dialog)
            return layout::Rect{};
        auto square = parts.marks.place(Action::open_settings);
        if (parts.runtime.battle && square.height > 0) {
            const int32_t side = std::min(square.height, help_top - options_bottom);
            square.x += (square.width - side) / 2;
            square.width = square.height = side;
        }
        return parts.on_canvas(square);
    };
    game.settings_facts = [](void* context, oa::app::SettingsFacts& facts) {
        const Parts& parts = of(context);
        const std::string menu = parts.marks.name();
        facts.shared_match =
            parts.in_match() &&
            (parts.runtime.in_room || menu == "f2menumultiplayer" || menu == "multiplayerexitmenu");
        facts.replay = parts.runtime.watch != nullptr;
        facts.game_controls = game_switch::switch_hooks().game_controls;
        facts.left_out = kLeftOut;
        facts.hacks_game = oa::data::mod_profile::kingdoms_base_game_id;
        facts.profile_hacks = parts.runtime.profile_hacks;
        facts.offered_renderers.assign(
            settings::kingdoms_renderers.begin(), settings::kingdoms_renderers.end()
        );
    };
    game.player_folder = [](void*, graphics::FolderButton button) -> std::filesystem::path {
        const auto* files = game_switch::current_request().files;
        if (files == nullptr)
            return {};
        switch (button) {
        case graphics::FolderButton::saves:
            return *files / "Kingdoms" / "Saves";
        case graphics::FolderButton::screenshots:
            return *files / "Kingdoms" / "Screenshots";
        case graphics::FolderButton::mods:
            return *files / "Kingdoms" / "Mods";
        }
        return {};
    };
    game.apply_game_rows = [](void* context,
                              const graphics::EngineSettings& before,
                              const graphics::EngineSettings& chosen,
                              SettingsStep step) { of(context).apply_rows(before, chosen, step); };
    game.classic_fonts_optional = true;
    game.classic_fonts = [](void* context, kit::Fonts& fonts) {
        const auto& store = of(context).runtime.store;
        if (!store)
            return false;
        try {
            auto loaded = load_classic_fonts(*store);
            if (loaded)
                fonts = std::move(*loaded);
            return loaded.has_value();
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: the Classic look has no fonts of the game's: "
                      << error.what() << '\n';
            return false;
        }
    };
    // What the game's own Options screen plays: its button on the main menu,
    // its OK, its Cancel and the buttons of its pages.
    game.play_sound = [](void* context, oa::app::LayerSound sound) {
        const auto& device = of(context).runtime.sound;
        if (!device)
            return;
        switch (sound) {
        case oa::app::LayerSound::open:
        case oa::app::LayerSound::press:
            return device->button("menubutton.wav");
        case oa::app::LayerSound::accept:
            return device->button("ok.wav");
        case oa::app::LayerSound::cancel:
            return device->button("cancel.wav");
        }
    };
    game.registered_pages = [](void* context) {
        Parts& parts = of(context);
        // The Library may have installed or removed one since the last time.
        if (!parts.runtime.user_folder.empty() && !parts.runtime.demo)
            list_mods(parts.runtime);
        const bool in_match = parts.in_match();
        auto request = game_switch::current_request();
        request.during_match = request.during_match || in_match;
        const auto pages = parts.pages.build(
            parts.details, request, game_switch::switch_hooks().choose_folder != nullptr
        );
        // The Mods row opens with the mod whose folder is stored. The row
        // itself is never stored, so the file is not told of it.
        const std::string row(settings::mods_row_key);
        parts.preferences[row] = parts.stored_preferences[row] = parts.pages.chosen_mod();
        return pages;
    };
    game.own_keys = [](void* context, oa::app::GameKeys& own) {
        own = game_keys(of(context).screen_keys.current().rows());
    };
    game.own_keys_generation = [](void* context) {
        return of(context).screen_keys.current().generation();
    };
    game.action_use =
        [](void* context, std::string_view action, oa::ui::key_bindings::PointerScheme) {
            return action_use(of(context).screen_keys.current().rows(), action);
        };
    game.key_contexts = [](void* context) { return of(context).key_contexts(); };
    game.library_facts = [](void* context, oa::app::LibraryFacts& facts) {
        facts.base_game = oa::data::mod_profile::kingdoms_base_game_id;
        facts.played = listed_mod(of(context).runtime);
        const auto* launch = of(context).runtime.launch;
        facts.mod_from_command_line = launch && launch->mod_from_command_line;
        // Every archive in the folder is mounted when the game starts, so an
        // expansion is a part of the game and not a choice.
        facts.content.fixed = true;
        const Runtime& runtime = of(context).runtime;
        if (!runtime.demo && runtime_calls::iron_plague_installed(runtime)) {
            const std::string iron_plague(oa::platform::kingdoms().expansions.front().id);
            facts.content.copied = {iron_plague};
            facts.content.enabled = {iron_plague};
        }
        facts.recordings = of(context).recordings_root();
        // A relay log leaves the list once the recording made of it is there.
        facts.replay_reader = {
            nullptr, {".tkd", ".cgr1"}, {".cgr1", ".tkd"}, &fill_kingdoms_recording
        };
    };
    // library_facts_generation stays null: the base game, the mod and the
    // folder are settled before a menu opens and hold until the run ends.
    // The connection screen has the Recordings button.
    game.library_allowed_here = [](void* context) {
        const Parts& parts = of(context);
        return !parts.in_match() &&
               (shown_room(parts.runtime) != BattleRoom::none ||
                (parts.runtime.opponents && parts.runtime.opponents->current() == "selectgame"));
    };
    game.setup_shown = [](void* context, oa::app::SetupShown& shown) {
        auto& parts = of(context);
        if (!room_setup_shown(parts.runtime, shown))
            return false;
        if (shown.kind == picker::Setup::multiplayer)
            parts.setup_offers(shown);
        return true;
    };
    game.get_room_package = [](void* context, std::string_view control) {
        of(context).get_room_package(control);
    };
    game.chosen_mutators = [](void* context) { return picker_mutators(of(context).runtime); };
    game.set_mutators = [](void* context, std::vector<oa::ui::mutator_picker::Chosen> set) {
        set_room_mutators(of(context).runtime, set);
    };
    game.set_brain =
        [](
            void* context, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every_seat
        ) { set_room_brain(of(context).runtime, slot, choice, every_seat); };
    return game;
}

oa::app::LayerWindow OaScreens::Parts::window_of(void* context) {
    Parts& parts = of(context);
    const Runtime& runtime = parts.runtime;
    auto shown = oa::app::layer_window(runtime.window ? runtime.window->shell() : nullptr);
    shown.menu_scaling = parts.current.menu_scaling;
    shown.touch_controls = parts.touch || game_switch::current_request().phone;
    shown.finger = parts.finger;
    shown.typing = &parts.wants_text;
    return shown;
}

oa::app::EngineServices OaScreens::Parts::engine_services() {
    oa::app::EngineServices engine{};
    engine.context = this;
    oa::app::bind_window_services<&Parts::window_of>(engine);
    engine.finger_reach = [](void* context, double canvas_per_pixel) {
        // The pick distance in the display's points, as the window's pixels,
        // then as the picture's, which the layer measures the scale in.
        const Parts& parts = of(context);
        const auto& window = parts.runtime.window;
        const auto view = parts.layer->view();
        const double density = window ? static_cast<double>(window->canvas().density) : 1.0;
        const double shown = view.picture.width > 0 ? static_cast<double>(view.picture_size.x) /
                                                          static_cast<double>(view.picture.width)
                                                    : 1.0;
        const double canvas = double{oa::ui::touch_hud::gadget_pick_points} * density * shown;
        const double per_pixel = canvas_per_pixel > 0.0 ? canvas_per_pixel : 1.0;
        return std::max(int32_t{1}, static_cast<int32_t>(std::lround(canvas / per_pixel)));
    };
    engine.touch_phone_class = [](void* context) {
        layout::MatchLayout laid{};
        if (!of(context).lay_out(laid))
            return false;
        const auto points = [&laid](int32_t pixels) {
            return static_cast<int>(pixels / std::max(laid.px_per_point, 0.001));
        };
        return oa::ui::touch_hud::classify_device(points(laid.width), points(laid.height)) ==
               oa::ui::touch_hud::DeviceClass::phone;
    };
    engine.preferences = [](void* context) { return &of(context).preferences; };
    engine.write_preferences = [](void* context) { of(context).write_preferences(); };
    oa::app::bind_settings_services<&Parts::servers_of>(engine);
    engine.settings_opening = [](void* context, oa::app::SettingsOpening& opening) {
        servers_of(context).opening(opening);
        // What Restore defaults puts back in this run, as the shell read it.
        if (const auto* stored = game_switch::switch_hooks().settings; stored != nullptr)
            opening.defaults = stored->defaults;
    };
    engine.apply_battle_camera = [](void* context, const graphics::EngineSettings& chosen) {
        Runtime& runtime = of(context).runtime;
        if (!runtime.battle)
            return;
        auto camera = read_camera_choices(
            runtime.preferences_file, keys_folder(runtime), played_mod(runtime), runtime.run_keys
        );
        camera.settings = chosen;
        set_battle_camera(*runtime.battle, camera);
    };
    engine.follow_language_fonts =
        [](void*, oa::platform::text_font::FontStack* stack, std::optional<uint64_t>& generation) {
            return follow_language_fonts(stack, generation);
        };
    engine.set_language_choice = [](void* context, std::string_view choice) {
        set_language_choice(&of(context).runtime, choice);
        of(context).marks.relabel();
    };
    engine.apply_graphics_packs =
        [](void* context, std::span<const std::string> off, bool shader_packages) {
            // The picture's binding leaves them out of the next frame and brings
            // back one turned on. The battle keeps its map's sun itself.
            const bool switched = !std::ranges::equal(oa::app::graphics_packs_off(), off);
            oa::app::set_graphics_packs_off(off);
            oa::app::set_shader_packages(shader_packages);
            if (switched && of(context).runtime.battle)
                set_battle_sun(*of(context).runtime.battle);
        };
    engine.apply_hack_overrides = [](void* context) {
        apply_hack_overrides(of(context).runtime, of(context).current);
    };
    engine.note_timing = [](void*, std::string_view phase, uint32_t began_ms) {
        // A check's standard output is the run's own report.
        if (oa::platform::log_files::lines_held_for_log())
            oa::platform::log_files::note_timing_span(phase, began_ms);
    };
    engine.screen_action_for_key = [](void* context, uint32_t key, uint16_t modifiers) {
        Parts& parts = of(context);
        // Editor prompts suspend the dispatcher. Resolve this key against
        // the layout without replaying the action that opened the prompt.
        auto events = parts.screen_keys.events();
        if (oa_layer::key_editor_capturing(*parts.layer))
            events = {};
        return oa_layer::screen_action_for_key(
            parts.screen_keys.current().resolver(), events, key, modifiers
        );
    };
    engine.action_events = [](void* context) { return of(context).screen_keys.events(); };
    engine.latch_chips = [](void* context, std::vector<oa::app::LatchChip>& chips) {
        chips.clear();
        for (auto& latch : oa_layer::key_latches(of(context).screen_keys.current().resolver()))
            chips.push_back(std::move(latch.chip));
    };
    engine.fill_keys_overlay = [](void* context, oa::ui::key_editor::OverlayInputs& inputs) {
        Parts& parts = of(context);
        oa_layer::fill_keys_overlay(
            parts.screen_keys.current().resolver(),
            parts.layout_shown(),
            parts.key_contexts(),
            parts.layer->screen_fonts(),
            inputs
        );
        inputs.text.actions = action_words();
        // The table gives many commands a second key, with Shift. The plain one is shown.
        for (auto& bound : inputs.resolved.actions)
            std::ranges::stable_sort(bound.chords, {}, [](const keys::BoundChord& chord) {
                return std::popcount(chord.chord.modifiers);
            });
        inputs.on.clear();
        for (auto& latch : oa_layer::key_latches(parts.screen_keys.current().resolver()))
            inputs.on.push_back({std::move(latch.chip.text), latch.chip.filled});
    };
    engine.keys_overlay_place = [](void* context) {
        Parts& parts = of(context);
        const auto& game = parts.layer->game();
        oa::ui::key_editor::OverlayInputs inputs;
        parts.layer->engine().fill_keys_overlay(context, inputs);
        return oa_layer::keys_overlay_place(*parts.layer, game.overlay_area(context), inputs);
    };
    oa_layer::bind_library_services(engine, &library_host);
    // Without the player's folder there are no packages to count.
    engine.library_mark = [](void* host) {
        return game_switch::current_request().files != nullptr ? oa_layer::library_mark(host)
                                                               : kit::OaButtonMark{};
    };
    fill_brain_feed(runtime, engine);
    mutator_feed.context = this;
    mutator_feed.inputs = [](void* context, picker::Setup) { return of(context).mutator_inputs(); };
    mutator_feed.generation = [](void* context) { return of(context).checks.generation; };
    mutator_feed.check = [](void* context, std::string_view id, const picker::Chosen& choice) {
        auto& parts = of(context);
        if (parts.in_match())
            return false;
        const auto listing =
            oa::data::mutator_library::list_installed(parts.runtime.mutators_folder);
        const auto& on = mutator_list_hold(parts.runtime).shown_on;
        return parts.mutator_verdict(listing, id, on, parts.check_mod(), true, &choice).state ==
               library::Verdict::State::checking;
    };
    engine.mutator_picker_feed = &mutator_feed;
    engine.mutator_list_hold = [](void* context) {
        return &mutator_list_hold(of(context).runtime);
    };
    engine.brain_list_hold = [](void* context) { return &brain_list_hold(of(context).runtime); };
    return engine;
}

// ---------------------------------------------------------------------------------------------
// The player's keys

keys::Contexts OaScreens::Parts::key_contexts() const {
    namespace actions = oa::data::input_actions;
    using actions::context_bit;
    keys::Contexts open;
    // A modal screen takes the input, so nothing under it is searched.
    if (layer->modal_shown(in_match()))
        open.active = context_bit("global") | context_bit("oa-screens");
    else if (runtime.showing_battle && runtime.battle)
        open = battle_key_contexts(*runtime.battle);
    else
        open.active = context_bit("global") | context_bit("menus");
    return open;
}

oa_layer::KeyLayoutShown OaScreens::Parts::layout_shown() {
    // Naming the layout lists the Keys folder, and the overlay asks at each frame.
    auto& now = screen_keys.current();
    if (!named_layout || named_layout->first != now.generation())
        named_layout.emplace(
            now.generation(), oa_layer::key_layout_shown(now.resolver(), keys_folder(runtime))
        );
    return named_layout->second;
}

void OaScreens::Parts::read_layout_choice() {
    // The shell stores a choice too, and the editor and the Library compare
    // their own with what is here: the shared one and each mod's.
    const auto request = game_switch::current_request();
    if (request.profile == nullptr)
        return;
    const auto file = prefs::load(*request.profile);
    const auto names_layout = [](const auto& stored) {
        return stored.first.starts_with(keys::layout_preference);
    };
    for (auto* values : {&preferences, &stored_preferences}) {
        std::erase_if(*values, names_layout);
        for (const auto& stored : file)
            if (names_layout(stored))
                values->insert(stored);
    }
}

void OaScreens::Parts::reload_keys() {
    screen_keys.reload();
    // A battle that has no camera yet reads the keys when it gets one.
    if (runtime.battle && battle_camera_ready(*runtime.battle))
        layer->engine().apply_battle_camera(this, current);
}

void OaScreens::Parts::show_layout(graphics::Dialog& dialog) {
    auto shown = layout_shown();
    dialog.key_layout_name =
        shown.name.empty() ? std::string(interface_text(oa::ui::key_editor::words::oa_default))
                           : std::move(shown.name);
    dialog.key_layout_changes = shown.changes;
    // What a mod chose for itself holds with that mod only.
    const auto own =
        preferences.find(std::string(keys::layout_preference) + "." + played_mod(runtime));
    dialog.key_layout_mod_only =
        own != preferences.end() && !own->second.empty() && own->second != "same";
}

void OaScreens::Parts::change_settings(const graphics::EngineSettings& chosen) {
    const auto before = current;
    current = chosen;
    // What else Settings under the screen has changed is not kept before its OK.
    const auto* open = layer->settings_dialog();
    const auto kept = open != nullptr ? open->opened : current;
    apply_rows(before, current, SettingsStep::changed);
    if (const auto& hooks = game_switch::switch_hooks(); hooks.accept_settings != nullptr)
        hooks.accept_settings(hooks.context, kept, false);
}

void OaScreens::Parts::set_left_click(bool on) {
    if (current.left_click_orders == on)
        return;
    auto chosen = current;
    chosen.left_click_orders = on;
    // Settings under the editor does not put the choice back.
    if (auto* open = layer->settings_dialog(); open != nullptr)
        open->opened.left_click_orders = open->chosen.left_click_orders = on;
    if (opened_options)
        opened_options->set_flag("InterfaceOptions", "UseLeftClickIface", on);
    change_settings(chosen);
}

oa_layer::KeyEditorHost OaScreens::Parts::key_editor_host() {
    oa_layer::KeyEditorHost host;
    host.context = this;
    host.layer = layer.get();
    host.game = game_surface();
    host.engine = engine_services();
    host.resolver = [](void* context) {
        Parts& parts = of(context);
        parts.read_layout_choice();
        parts.screen_keys.reload();
        return &parts.screen_keys.current().resolver();
    };
    host.mod_name = [](void* context) {
        const auto& mod = of(context).runtime.profile;
        return mod ? mod->name : std::string{};
    };
    host.action_words = action_words();
    host.one_run = [](void* context) { return of(context).runtime.run_keys.chosen(); };
    host.keys_folder = [](void* context) { return keys_folder(of(context).runtime); };
    host.log = [](void* context, std::string_view line) {
        of(context).runtime.pending.push_back("Keys: " + std::string(line));
    };
    host.modifiers_held = [](void* context) { return of(context).held_modifiers; };
    host.save_preferences = [](void* context, bool changed) {
        if (changed)
            of(context).write_preferences();
    };
    host.set_pointer_scheme = [](void* context, keys::PointerScheme scheme) {
        of(context).set_left_click(scheme == keys::PointerScheme::left_click);
    };
    host.change_settings = [](void* context, const graphics::EngineSettings& chosen) {
        of(context).change_settings(chosen);
        return std::optional<std::string>{};
    };
    host.show_layout = [](void* context, std::string_view, std::string_view) {
        Parts& parts = of(context);
        const std::string name = parts.layout_shown().name;
        parts.runtime.pending.push_back(
            "Key layout in use: " + (name.empty() ? std::string("OA default") : name)
        );
        if (auto* open = parts.layer->settings_dialog(); open != nullptr)
            parts.show_layout(*open);
    };
    host.reload_keys = [](void* context) { of(context).reload_keys(); };
    host.keys_saved = [](void* context) {
        Parts& parts = of(context);
        parts.runtime.pending.emplace_back("Key layout saved");
        if (auto* open = parts.layer->settings_dialog(); open != nullptr)
            parts.show_layout(*open);
        // The Library under the editor counts the changes.
        if (parts.layer->find(oa_layer::library_screen_name) != nullptr)
            parts.read_library();
    };
    host.keyboard_shape = [](void*, const keys::KeyboardMap& map) {
        return oa_layer::keyboard_shape(map);
    };
    static constexpr auto window_of = [](void* context) {
        return of(context).layer->engine().window(context);
    };
    host.unattended = [](void* context) {
        return oa_layer::key_file_dialog_unanswered(false, window_of(context));
    };
    if (oa_layer::has_key_file_dialog())
        host.pick_file = [](void* context,
                            bool save,
                            const std::filesystem::path& start,
                            const std::string& title) {
            return oa_layer::pick_key_file(window_of(context), save, start, title);
        };
    host.game_folder = [](void* context) { return of(context).runtime.folder; };
    return host;
}

// ---------------------------------------------------------------------------------------------
// The keys overlay

bool OaScreens::Parts::overlay_shown() const {
    return layer->find(oa::ui::key_editor::name_keys_overlay) != nullptr;
}

bool OaScreens::Parts::battle_played() const {
    // A panel of the game over the battle takes its keys, and the overlay goes.
    return runtime.showing_battle && runtime.battle && !runtime.chooser && !runtime.options_dialog;
}

std::string OaScreens::Parts::overlay_stamp() {
    const auto open = key_contexts();
    std::ostringstream stamp;
    stamp << open.active << '|' << open.conditions << '|' << screen_keys.current().generation()
          << '|' << interface_text(oa::ui::key_editor::words::oa_default);
    for (const auto& latch : oa_layer::key_latches(screen_keys.current().resolver()))
        stamp << '|' << latch.chip.text << (latch.chip.filled ? '+' : '-');
    return stamp.str();
}

/// Opens the keys overlay over the battle, or closes the open one.
void OaScreens::Parts::toggle_overlay() {
    oa_layer::KeysOverlayHost host;
    host.context = this;
    host.layer = layer.get();
    host.playing = [](void* context) { return of(context).battle_played(); };
    host.stamp = [](void* context) { return of(context).overlay_stamp(); };
    host.edit_keys = [](void* context) {
        Parts& parts = of(context);
        if (!oa_layer::open_key_editor(parts.key_editor_host(), false, {}, {}))
            return false;
        // The battle menu under the editor has its keys back once it closes.
        parts.marks.leave();
        return true;
    };
    oa_layer::toggle_keys_overlay(host);
}

/// Opens or closes the keys overlay where the last key asks for it.
///
/// @return true when the battle does not see the key
bool OaScreens::Parts::take_overlay_key() {
    const bool asked = std::ranges::any_of(screen_keys.events(), [](const auto& fired) {
        return fired.action == "ui.keys-overlay" && fired.phase == keys::Phase::pressed;
    });
    if (!asked || !battle_played())
        return false;
    toggle_overlay();
    return true;
}

/// Gives the pointer to the keys overlay. A press the battle took stays the
/// battle's until it is let go, wherever the pointer is then.
///
/// @param event the event
/// @return true when the battle does not see it
bool OaScreens::Parts::take_overlay_pointer(const MenuEvent& event) {
    const bool press = event.kind == MenuEvent::Kind::press;
    const bool release = event.kind == MenuEvent::Kind::release;
    const bool wheel = event.kind == MenuEvent::Kind::wheel;
    if (!press && !release && !wheel && event.kind != MenuEvent::Kind::move)
        return false;
    const bool of_field = field_pressed;
    if (release)
        field_pressed = false;
    // Under the battle's menu the pointer reaches the layer with the menu's button.
    const bool given = overlay_shown() && !of_field && (wheel || !game_menu_shown());
    if (given && layer->take_input(input_of(event)))
        return true;
    field_pressed = field_pressed || (press && in_match());
    return false;
}

bool OaScreens::Parts::covers_frame() const {
    const bool in_battle = in_match();
    return layer->modal_shown(in_battle) || !setup_buttons(runtime).empty() ||
           (in_battle && layer->match_button_shown());
}

// ---------------------------------------------------------------------------------------------
// The Library

void OaScreens::Parts::host_library() {
    library_host.context = this;
    library_host.match_tabs = true;
    library_host.model.text.shown = [](void*, std::string_view word) {
        return interface_text(word);
    };
    library_host.model.key_hooks.moves = [this](std::string_view from, std::string_view to) {
        return layout_moves(from, to);
    };
    library_host.refreshed = false;
    library_host.prepare = [](void* context, oa_layer::LibraryHost&, bool) {
        of(context).start_offers();
        of(context).refresh_offers();
        of(context).read_library();
        of(context).scan_recordings();
    };
    library_host.rebuild = [](void* context, oa_layer::LibraryHost&) {
        of(context).read_library();
    };
    library_host.show_rows = [](void* context, const kit::DisplayList& list) {
        auto& parts = of(context);
        parts.pump_map_pictures(list);
        if (!parts.pictures || parts.in_match())
            return;
        const auto& model = parts.library_host.model;
        if (parts.queue_installed_pictures) {
            parts.pictures->request_installed(model.inputs);
            parts.queue_installed_pictures = false;
        }
        parts.pictures->request_visible(model, list);
    };
    library_host.perform =
        [](void* context, oa_layer::LibraryHost&, const library::ScreenResult* result) {
            auto& parts = of(context);
            if (result)
                return parts.perform(*result);
            if (parts.pictures)
                parts.pictures->drop_all();
            if (parts.room.maps)
                parts.room.maps->refresh();
            refresh_room_maps(parts.runtime);
            return LayerAnswer::none;
        };
}

oa::app::LibraryFacts OaScreens::Parts::library_facts() const {
    oa::app::LibraryFacts facts;
    layer->game().library_facts(layer->game().context, facts);
    return facts;
}

oa::base::sha256::Digest OaScreens::Parts::check_mod() const {
    if (!runtime.store)
        return {};
    const auto digest = oa::base::sha256::to_hex(
        runtime.profile ? runtime.profile->sim_hash : oa::base::sha256::Digest{}
    );
    return content::mod_digest_of(
        {digest.data(), digest.size()},
        runtime.profile.get(),
        oa::platform::kingdoms().id,
        library_facts().content.enabled,
        runtime.store->loose_roots(),
        runtime.store->mount_paths()
    );
}

library::Verdict OaScreens::Parts::mutator_verdict(
    const oa::data::mutator_library::Listing& listing,
    std::string_view id,
    std::span<const picker::Chosen> on,
    const oa::base::sha256::Digest& mod,
    bool start,
    const picker::Chosen* changed
) {
    using State = library::Verdict::State;
    if (!runtime.store)
        return {};
    const auto list = oa_layer::resolve_shown_list(listing, id, on, &checks.digests, changed);
    if (!list)
        return {
            State::failed, std::string(interface_text(library::words::check_mutator_unreadable))
        };
    const mut::VerdictKey key{mut::loadout_digest(mut::loadout_of(*list)), mod, OA_ENGINE_VERSION};
    if (checks.pending(key, &MutatorCheck::key))
        return {State::checking};
    if (!checks.loaded) {
        checks.records = content::read_mutator_verdicts(runtime.mutators_folder.parent_path());
        checks.loaded = true;
    }
    if (start) {
        mut::DryRunJob job;
        const auto roots = runtime.store->loose_roots();
        const auto mounts = runtime.store->mount_paths();
        job.loose_roots.assign(roots.begin(), roots.end());
        job.mounts.assign(mounts.begin(), mounts.end());
        const auto played = listed_mod(runtime);
        job.input = mutator_input(*list, played.id, played.version, 1);
        job.mod_label = content::mod_label_of(runtime.profile.get());
        job.key = key;
        MutatorCheck request;
        request.id = id;
        request.key = key;
        request.work = content::dry_run_work(std::move(job), request.id);
        content::wait_turn(checks.waiting, std::move(request));
        checks.start();
        return {State::checking};
    }
    const auto* record = mut::find_verdict(checks.records, key);
    if (!record)
        return {};
    const auto& text = library_host.model.text;
    auto verdict = library::verdict_of_record(*record, text);
    library::apply_map_fact(verdict, *record, oa_layer::list_declares_maps(*list), text);
    return verdict;
}

library::Verdict OaScreens::Parts::brain_verdict(const library::Installed& row, bool start) {
    using State = library::Verdict::State;
    const auto* installed = content::brain_at(checks.installed.brains, row.folder);
    if (!installed)
        return {};
    const auto played = listed_mod(runtime);
    const oa::app::BrainVerdictKey key{
        row.key, row.version, installed->package_sha256, played.id, played.version
    };
    if (checks.pending(key, &MutatorCheck::brain_key))
        return {State::checking};
    if (start) {
        auto sides = std::make_unique<data::defs_sides::SideTable>();
        if (!runtime.store ||
            !read_table(
                *runtime.store, "gamedata/sidedata.tdf", *sides, data::defs_sides::load_text
            )) {
            checks.brains[row.key] = {
                key,
                {State::failed, std::string(interface_text(library::words::check_sides_unreadable))}
            };
        } else {
            MutatorCheck request;
            request.kind = CheckKind::brain;
            request.id = row.key;
            request.brain_key = key;
            request.brain_work = brain_check(
                row.folder,
                row.key,
                {sides->sides, static_cast<std::size_t>(sides->count)},
                runtime.profile.get(),
                library_host.model.inputs.content.enabled,
                std::string(library::shown(library_host.model.text, library::words::fits_this_game))
            );
            content::wait_turn(checks.waiting, std::move(request));
            checks.start();
            return {State::checking};
        }
    }
    const auto kept = checks.brains.find(row.key);
    if (kept != checks.brains.end() && kept->second.first == key)
        return kept->second.second;
    return {};
}

picker::Inputs OaScreens::Parts::mutator_inputs() {
    auto& hold = mutator_list_hold(runtime);
    oa_layer::MutatorListSources sources;
    sources.folder = runtime.mutators_folder;
    sources.played = listed_mod(runtime);
    sources.base_game = oa::data::mod_profile::kingdoms_base_game_id;
    sources.base_name = oa::platform::kingdoms().profile_name;
    auto built = oa_layer::build_mutator_inputs(hold, sources);
    const auto mod = check_mod();
    for (auto& row : built.inputs.mutators)
        if (row.installed)
            row.verdict = mutator_verdict(built.installed, row.id, hold.shown_on, mod, false);
    return std::move(built.inputs);
}

void OaScreens::Parts::read_library() {
    library::Inputs inputs;
    inputs.in_match = in_match();
    inputs.games = game_switch::current_games();
    // Packages are installed in the folder every game reads, not in the one
    // Kingdoms keeps its own files in.
    const auto request = game_switch::current_request();
    const oa::app::LibraryFacts facts = library_facts();
    inputs.content = facts.content;
    inputs.mod_from_command_line = facts.mod_from_command_line;
    inputs.version_text = content::this_engine_text();
    if (const auto& updates = game_switch::switch_hooks().updates; updates.note != nullptr)
        if (const std::string note = updates.note(updates.context); !note.empty())
            inputs.version_text += " \u00b7 " + note;
    if (request.files != nullptr) {
        if (runtime.package_timing != nullptr)
            arrivals.timing = *runtime.package_timing;
        const std::string problems = content::fill_library_packages(
            inputs,
            *request.files,
            chosen_mod.value_or(runtime.mod_folder),
            runtime.folder,
            facts,
            &checks.installed,
            true,
            &arrived_kinds,
            &arrivals
        );
        if (!problems.empty())
            std::cerr << "open-annihilation: library: " << problems << '\n';
        if (offers.running() && request.profile != nullptr)
            offers.add_to(inputs, *request.files, prefs::load(*request.profile));
        const auto& shown = library_host.model.inputs;
        if (changing)
            content::keep_changing_row(inputs, shown, changing->kind, changing->key);
        if (const auto arriving = arrivals.waiting())
            content::keep_changing_row(inputs, shown, arriving->kind, arriving->key);
    }
    inputs.changing = changing;
    read_layout_choice();
    oa::app::content::fill_key_preferences(
        inputs,
        preferences,
        current.left_click_orders,
        oa::app::content::own_change_count(
            oa::data::key_library::list_installed(keys_folder(runtime)), keys::builtin_layout_id
        )
    );
    inputs.brain_lab_offered = false;
    inputs.default_brain = content::preferred_brain(preferences);
    const auto& language = oa::data::languages::interface_language();
    inputs.language.tag = language.tag;
    if (language.tag != oa::data::languages::english().tag)
        inputs.language.name = language.endonym;
    if (language.english_name != language.endonym)
        inputs.language.english = language.english_name;
    const auto mod = check_mod();
    for (auto& package : inputs.installed) {
        if (package.mutator)
            package.mutator->verdict =
                mutator_verdict(checks.installed.mutators, package.key, {}, mod, false);
        if (package.brain)
            package.brain->verdict = brain_verdict(package, false);
        if (package.kind != library::Kind::language || package.key != language.tag)
            continue;
        package.in_use = true;
        inputs.language.pack = package.name;
        inputs.language.version = package.version;
        inputs.language.revision = package.revision;
    }
    inputs.games.only_section = false;
    inputs.replays = library_host.model.inputs.replays;
    offer_recordings(inputs.replays);
    if (pictures) {
        pictures_seen = pictures->generation();
        pictures->apply(inputs);
        queue_installed_pictures = true;
    }
    library::refresh_screen(library_host.model, library_host.state, std::move(inputs));
    library_host.update_count = library::update_count(library_host.model);
    library_host.refreshed = true;
    ++library_host.model_revision;
}

LayerAnswer OaScreens::Parts::perform(const library::ScreenResult& result) {
    if (result.action == library::Action::close)
        return LayerAnswer::close;
    const auto& inputs = library_host.model.inputs;
    if (result.game) {
        switching = game_switch::press_game(*result.game, inputs.in_match, inputs.games);
        if (switching)
            return LayerAnswer::close;
    }
    if (result.action == library::Action::uninstall) {
        ask_uninstall(result.entry);
        return LayerAnswer::redraw;
    }
    if (act_on_recordings(result) || act_on_offers(result))
        return LayerAnswer::redraw;
    if (result.action == library::Action::use_layout) {
        use_layout();
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::edit_keys) {
        (void)oa_layer::open_key_editor(key_editor_host(), false, {}, {});
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::settings) {
        (void)open_settings(true);
        return LayerAnswer::redraw;
    }
    const auto& model = library_host.model;
    const auto* entry = library::find_entry(model, result.entry);
    if (result.action == library::Action::roll_back) {
        const auto* user = game_switch::current_request().files;
        if (user && !inputs.in_match && entry && entry->installed && entry->installed->kept) {
            auto asked = content::library_roll_back_question(*entry->installed, model.text);
            const auto confirm = asked.primary_button;
            show(
                std::move(asked),
                library_id,
                [this, id = entry->id, row = *entry->installed, confirm](int32_t button) {
                    if (button == confirm)
                        roll_back(id, row);
                }
            );
        }
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::check_with_mod) {
        if (!inputs.in_match && entry && entry->installed) {
            const auto& package = *entry->installed;
            if (package.brain)
                (void)brain_verdict(package, true);
            else if (package.mutator)
                (void)mutator_verdict(
                    checks.installed.mutators, package.key, {}, check_mod(), true
                );
            read_library();
        }
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::open_folder) {
        if (entry && entry->installed) {
            const auto opening = open_folder(entry->installed->folder);
            if (!opening.opened)
                show_failure(notice_of(
                    std::string(library::action_text(*result.action, model.text)),
                    opening.reason.empty()
                        ? std::string(interface_text(oa::app::file_manager_failed_text))
                        : opening.reason
                ));
        }
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::use_by_default) {
        if (entry && entry->id.kind == library::Kind::brain &&
            (entry->installed || library::is_built_in_brain(entry->id)))
            keep_brain(library::is_built_in_brain(entry->id) ? std::string_view{} : entry->id.key);
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::use_now) {
        if (entry && library::package_can_run(model, *entry)) {
            const std::string tag = library::is_built_in_language(entry->id)
                                        ? std::string(library::built_in_language_tag(entry->id))
                                        : entry->id.key;
            offer_language_packs(runtime);
            const auto* language = oa::data::languages::find_by_tag(tag);
            if (language && oa::data::languages::playable(*language)) {
                apply_language(runtime, tag);
                read_library();
            } else {
                show_failure(notice_of(
                    std::string(library::entry_name(*entry)),
                    std::string(interface_text("Not available here"))
                ));
            }
        }
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::play_now && !library::is_base_game(result.entry)) {
        ask_switch(*result.action, result.entry);
        return LayerAnswer::redraw;
    }
    if (result.action == library::Action::switch_off ||
        result.action == library::Action::play_now) {
        for (const auto& mod : model.entries) {
            if (mod.id.kind != library::Kind::mod || !mod.installed || !mod.installed->playing)
                continue;
            auto asked = library::switch_off_question(model.text);
            const auto confirm = asked.primary_button;
            show(std::move(asked), library_id, [this, confirm, id = mod.id](int32_t button) {
                if (button == confirm)
                    ask_switch(library::Action::switch_off, id);
            });
            break;
        }
        return LayerAnswer::redraw;
    }
    return result.redraw || result.game ? LayerAnswer::redraw : LayerAnswer::none;
}

void OaScreens::Parts::ask_switch(library::Action action, const library::EntryId& id) {
    if (const auto refusal = switch_mod(action, id); !refusal.empty())
        show_failure(library::switch_refused_note(refusal, library_host.model.text));
}

std::string OaScreens::Parts::switch_mod(library::Action action, const library::EntryId& id) {
    const auto& hooks = game_switch::switch_hooks();
    const auto& model = library_host.model;
    const auto* entry = library::find_entry(model, id);
    if (!hooks.act_on_package || !entry || !entry->installed || !library::can_switch(model))
        return {};
    if (action == library::Action::play_now) {
        // The start ends on a mod it cannot play, so that is found out here.
        oa::app::ModChoice choice;
        choice.preferences = &preferences;
        choice.game = oa::data::mod_profile::kingdoms_base_game_id;
        const auto check =
            oa::app::check_picked_mod_folder(entry->installed->folder, runtime.folder, choice);
        for (const auto& line : check.errors)
            std::cerr << "open-annihilation: the mod chosen: " << line << '\n';
        if (!check.refusal.empty())
            return std::string(interface_text(check.refusal));
        if (check.without_profile)
            return std::string(interface_text("That folder's oamod.yaml cannot be read."));
    }
    try {
        if (!hooks.act_on_package(hooks.context, action, model, id).reload)
            return {};
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: " << failure.what() << '\n';
        return std::string(interface_text("Settings were not saved."));
    }
    if (hooks.restart && hooks.request.profile) {
        if (hooks.library_return && layer->find(oa_layer::library_screen_name))
            hooks.library_return->emplace().keep(model, library_host.state);
        // This run keeps the old mod's files open. The next start reads the
        // stored choice, and the Library then changes no folder in use.
        hooks.restart(hooks.context, runtime.folder);
        switching = true;
        return {};
    }
    if (action == library::Action::switch_off)
        chosen_mod.emplace();
    else
        chosen_mod = entry->installed->folder;
    read_library();
    return {};
}

void OaScreens::Parts::keep_brain(std::string_view id) {
    try {
        if (content::choose_default_brain(preferences, id))
            write_preferences();
    } catch (const std::exception& failure) {
        read_preferences();
        show_failure(notice_of(std::string(interface_text("Use by default")), failure.what()));
    }
    read_library();
}

void OaScreens::Parts::use_layout() {
    auto& model = library_host.model;
    const auto used = library::key_use_result(model);
    if (!used)
        return;
    const auto undo =
        oa_layer::apply_key_use(key_editor_host(), *used, model.key_use, model.inputs.played.id);
    auto told = oa_layer::key_use_notice(model, *used);
    library::close_key_use(model);
    read_library();
    show(std::move(told), library_id, [this, undo](int32_t button) {
        if (button != oa_layer::key_use_undo_button)
            return;
        oa_layer::undo_key_use(key_editor_host(), undo);
        read_library();
    });
}

library::KeyMoves OaScreens::Parts::layout_moves(std::string_view from, std::string_view to) {
    const BattleKeys& now = screen_keys.current();
    auto own = game_keys(now.rows());
    oa::app::content::KeyReading reading;
    reading.map = now.keyboard();
    reading.game = std::move(own.table);
    reading.mod = std::move(own.menus);
    reading.left_click = current.left_click_orders;
    const oa::app::GameSurface surface = game_surface();
    reading.action_use = surface.action_use;
    reading.action_context = surface.context;
    return oa::app::content::key_moves_between(keys_folder(runtime), from, to, reading);
}

void OaScreens::Parts::ask_uninstall(const library::EntryId& entry) {
    const auto& model = library_host.model;
    const library::Entry* found = library::find_entry(model, entry);
    if (found == nullptr || found->installed == nullptr)
        return;
    const auto step = library::uninstall_step(model, *found);
    if (step == library::UninstallStep::off)
        return;
    if (step != library::UninstallStep::ask) {
        show_failure(library::uninstall_notice(*found, step, model.text));
        return;
    }
    kit::Question asked = library::uninstall_question(
        model, *found, package_folder_label(*found->installed), model.text
    );
    const auto confirm = asked.primary_button;
    show(std::move(asked), library_id, [this, entry, confirm](int32_t button) {
        if (button == confirm)
            uninstall(entry);
    });
}

void OaScreens::Parts::uninstall(const library::EntryId& entry) {
    const auto& hooks = game_switch::switch_hooks();
    if (hooks.act_on_package == nullptr)
        return;
    const auto& model = library_host.model;
    const auto done = hooks.act_on_package(hooks.context, library::Action::uninstall, model, entry);
    if (done.waiting) {
        changing = library::PackageChange{entry.registry, entry.kind, entry.key, true};
        read_library();
        return;
    }
    show_uninstalled(entry, done);
}

void OaScreens::Parts::roll_back(const library::EntryId& entry, const library::Installed& row) {
    const auto* user = game_switch::current_request().files;
    if (user == nullptr)
        return;
    if (runtime.package_timing != nullptr)
        roll_back_worker.timing = *runtime.package_timing;
    const auto& model = library_host.model;
    content::roll_back_library_package(
        roll_back_worker,
        *user,
        runtime.folder,
        model.inputs,
        row,
        model.text,
        [this](std::optional<kit::Question> failure) {
            changing.reset();
            read_library();
            if (failure)
                show_failure(std::move(*failure));
        }
    );
    if (!roll_back_worker.busy())
        return;
    changing = library::PackageChange{entry.registry, entry.kind, entry.key, false};
    read_library();
}

void OaScreens::Parts::pump_changes() {
    if (in_match() && layer->find(oa_layer::library_screen_name) == nullptr)
        return;
    (void)roll_back_worker.pump();
    const auto& hooks = game_switch::switch_hooks();
    if (changing && changing->removes && hooks.end_package_action != nullptr) {
        if (const auto done = hooks.end_package_action(hooks.context); !done.waiting) {
            const library::EntryId entry{changing->registry, changing->kind, changing->key};
            changing.reset();
            read_library();
            show_uninstalled(entry, done);
        }
    }
    // Reading the folders installs the next package that waits, which is not
    // done while a battle uses the player's files.
    if (arrivals.ended() && !in_match())
        read_library();
}

void OaScreens::Parts::show_uninstalled(
    const library::EntryId& entry, const game_switch::PackageActionResult& done
) {
    const auto& model = library_host.model;
    const library::Entry* still = library::find_entry(model, entry);
    if (done.blocked && *done.blocked != library::UninstallStep::ask &&
        *done.blocked != library::UninstallStep::off && still != nullptr) {
        show_failure(library::uninstall_notice(*still, *done.blocked, model.text));
        return;
    }
    if (!done.reload) {
        const std::string name =
            still != nullptr ? std::string(library::entry_name(*still)) : entry.key;
        show_failure(
            library::uninstall_failed_notice(
                name, done.problem.value_or(library::UninstallProblem::not_moved), model.text
            )
        );
        return;
    }
    if (entry.kind == library::Kind::brain && model.inputs.default_brain == entry.key)
        keep_brain({});
    else
        read_library();
    // The shell has forgotten the choice of a layout that is gone.
    if (entry.kind == library::Kind::key_layout) {
        reload_keys();
        if (auto* open = layer->settings_dialog(); open != nullptr)
            show_layout(*open);
    }
}

// ---------------------------------------------------------------------------------------------
// Files opened from the desktop

void OaScreens::Parts::pump_files() {
    if (!runtime.window)
        return;
    installer.poll_handed_files(layer->engine().window(this));
    (void)installer.discarder.step();
    if (installer.advance(true) || installer.stage != Installer::Stage::idle)
        return;
    if (switching || !main_marks_shown() || layer->modal_shown(false) || !replay_source.empty())
        return;
    if (installer.tell_waited_change())
        return;
    // One change to the player's packages at a time.
    if (changing || arrivals.busy())
        return;
    const auto* user = game_switch::current_request().files;
    if (user && !user->empty()) {
        if (const auto file = install::take_package_file(install::OriginKind::file)) {
            (void)installer.begin(*file);
            return;
        }
    }
    if (install::registry_files_waiting())
        start_offers();
    if (offers.running()) {
        if (const auto path = install::take_registry_file()) {
            const auto file = oa::app::bring_opened_file(*path);
            oa_layer::open_registry_file(
                registry_host(), oa::platform::path_to_utf8(path->filename()), file
            );
            oa::app::release_brought_file(*path, file.readable);
            return;
        }
    }
    if (const auto path = install::take_replay_file()) {
        const auto file = oa::app::bring_opened_file(*path);
        if (!file.brought) {
            layer->show_replay_notice(file.why);
            return;
        }
        replay_source = *path;
        replay_copy = file.readable;
        import_recording(replay_copy);
    }
}

void OaScreens::Parts::Installer::show_prompt(kit::Question made) {
    if (prompt != nullptr) {
        prompt->question() = std::move(made);
        prompt->changed();
        return;
    }
    oa_layer::QuestionScreen::Host host;
    // The install takes the question off itself once it is done with it.
    host.answer = [this](int32_t button) {
        answer(button);
        return false;
    };
    prompt = parts.push_question(std::move(made), library_id, std::move(host));
}

void OaScreens::Parts::Installer::update_prompt(kit::Question made) {
    if (prompt == nullptr) {
        show_prompt(std::move(made));
        return;
    }
    auto& shown = prompt->question();
    made.hovered = shown.hovered;
    made.pressed = shown.pressed;
    shown = std::move(made);
    prompt->changed(false);
}

void OaScreens::Parts::Installer::hide_prompt() {
    // Let go first, so that its leaving sets nothing aside.
    if (const auto* leaving = std::exchange(prompt, nullptr); leaving != nullptr)
        parts.layer->close(leaving);
}

void OaScreens::Parts::Installer::fail_prompt(std::string why) {
    if (prompt == nullptr)
        return;
    prompt->question().failure = std::move(why);
    prompt->changed();
}

fs::path OaScreens::Parts::Installer::packages_folder() const {
    const auto* files = game_switch::current_request().files;
    return files != nullptr ? *files : fs::path{};
}

std::string_view OaScreens::Parts::Installer::game_id() const {
    return oa::platform::kingdoms().id;
}

install::PackageOptions
OaScreens::Parts::Installer::options_for(const install::PackageKind& /*kind*/) const {
    install::PackageOptions options;
    options.preferences = &parts.preferences;
    options.game_folder = parts.runtime.folder;
    options.game = oa::platform::kingdoms().profile_id;
    return options;
}

bool OaScreens::Parts::Installer::plays(
    const install::PackageKind& kind, const fs::path& folder
) const {
    std::error_code error;
    return kind.name == "oamod" && !parts.runtime.mod_folder.empty() &&
           fs::equivalent(parts.runtime.mod_folder, folder, error);
}

bool OaScreens::Parts::Installer::offers_play(const install::PackageKind& kind) const {
    return kind.name == "oamod" && library::can_switch(parts.library_host.model);
}

void OaScreens::Parts::Installer::changed(
    const install::PackageKind& kind, const fs::path& /*folder*/
) {
    (void)parts.take_in(kind);
    parts.read_library();
}

bool OaScreens::Parts::take_in(const install::PackageKind& kind) {
    if (runtime.in_room && runtime.lan && room.maps) {
        if (kind.name == "oamap") {
            room.maps->refresh();
            refresh_room_maps(runtime);
            runtime.room_stale = true;
        }
        if (kind.name == "oamut" && runtime.lan->missing_mutators()) {
            if (!runtime.lan->recheck_loadout())
                fail(runtime, "Could not send the guest's settings.");
            runtime.room_stale = true;
        }
    }
    if (kind.name == "oamut" && !runtime.mutators.empty()) {
        const auto* lan = runtime.in_room ? runtime.lan.get() : nullptr;
        const bool guest = lan && !lan->info(lan->game().local_seat).host;
        if (runtime.launch_mutators && !guest) {
            set_room_mutators(runtime, picker_mutators(runtime));
        } else {
            // A guest's picker shows the host's list. Refresh the player's own choices
            // in place, keeping any paths and options named on the command line.
            const auto listing = oa::data::mutator_library::list_installed(runtime.mutators_folder);
            for (auto& item : runtime.mutators) {
                if (auto updated = mut::resolve_choice(item.choice, listing)) {
                    updated->clashes = item.clashes;
                    item = std::move(*updated);
                }
            }
            // The guests of a host's room hear of the new release, as from the picker.
            if (lan && !guest && !runtime.war_room_launch_active) {
                runtime.lan->set_loadout(
                    runtime.profile.get(), runtime.mutators, runtime.mutators_folder
                );
                if (auto problem = runtime.lan->resend_loadout(); !problem.empty())
                    (void)connection_error(runtime, std::move(problem));
            }
        }
    }
    if (kind.name == "oalang")
        follow_interface_language(runtime);
    // The layout chosen may be the one that has just arrived.
    else if (kind.name == "oakeys")
        reload_keys();
    else
        return false;
    return true;
}

oa::app::FolderOpening OaScreens::Parts::Installer::show_folder(const fs::path& folder) {
    return parts.open_folder(folder);
}

std::string OaScreens::Parts::Installer::play(const fs::path& folder) {
    const auto& entries = parts.library_host.model.entries;
    const auto found = std::ranges::find_if(entries, [&folder](const library::Entry& entry) {
        return entry.installed && entry.installed->folder == folder;
    });
    if (found != entries.end()) {
        const auto id = found->id;
        if (auto refusal = parts.switch_mod(library::Action::play_now, id); !refusal.empty())
            return refusal;
    }
    // The switch starts the game again by itself. A run that keeps no
    // preferences only chooses the mod.
    if (!parts.switching && parts.chosen_mod != folder) {
        oa::app::log_package_install(
            oa::platform::path_to_utf8(folder) + ": the Library did not switch to it"
        );
        return std::string(interface_text("That folder cannot be played; the log says why."));
    }
    return {};
}

bool OaScreens::Parts::Installer::restart() {
    const auto& hooks = game_switch::switch_hooks();
    if (hooks.restart == nullptr)
        return false;
    hooks.restart(hooks.context, parts.runtime.folder);
    parts.switching = true;
    return true;
}

// ---------------------------------------------------------------------------------------------
// What the registries offer the Library

oa_layer::RegistryHost OaScreens::Parts::registry_host() {
    return {
        *layer,
        offers.session().service(),
        [this] {
            offers.registries_notice.clear();
            read_library();
        },
        nullptr,
        [this](auto id, auto url) {
            if (!in_match())
                pictures->request(id, url);
        },
        [this](auto id, auto url) { return pictures->cached(id, url); }
    };
}

void OaScreens::Parts::start_offers() {
    // A session without a start or a profile, as a test makes, has no
    // registries of the player's.
    const auto request = game_switch::current_request();
    if (offers.running() || runtime.launch == nullptr || request.profile == nullptr ||
        request.files == nullptr || request.files->empty())
        return;
    const auto facts = tour_facts(*runtime.launch);
    offers.start(
        *request.files,
        runtime.launch->data_folder,
        prefs::load(*request.profile),
        current.developer_mode,
        !facts.unattended && !facts.headless_check
    );
    auto folder = offers.session().service().content_folder();
    if (!folder.empty())
        folder /= content::pictures_folder_name;
    pictures = std::make_unique<content::PictureCache>(folder, &pause_pictures);
}

void OaScreens::offer_room_packages(LanRoom& lan) {
    auto& parts = *parts_;
    parts.room = {};
    parts.room.maps.emplace(
        packages_folder(parts.runtime) / std::string(install::oamap::maps_folder_name)
    );
    lan.offer_packages(
        [&parts](std::string_view name) -> std::optional<oa::netgame::PresenceMapPack> {
            const auto* map = parts.room.maps->find(name, true);
            if (!map)
                return {};
            parts.start_offers();
            return packages::map_record(
                *map,
                parts.offers.running() ? parts.offers.session().service().snapshot().get() : nullptr
            );
        },
        // A pack installed from a file has no catalogue origin, but the same SHA-256.
        [&parts](const oa::netgame::PresenceMapPack& host) {
            const auto wanted = mp::host_pack_of(host);
            const auto local =
                packages::local_pack(parts.room.maps->maps(), wanted.id, wanted.sha256);
            return local.installed && local.sha256 == wanted.sha256;
        },
        // The online battle room has no button for the host's mutators.
        !parts.runtime.war_room_launch_active
    );
}

std::string OaScreens::other_pack_release(const LanRoom& lan) const {
    const auto* host = lan.host_loadout();
    if (!host || !host->map_pack || !parts_->room.maps || !lan.missing_pack())
        return {};
    const auto wanted = mp::host_pack_of(*host->map_pack);
    const auto local = packages::local_pack(parts_->room.maps->maps(), wanted.id, wanted.sha256);
    if (!local.installed || local.sha256 == wanted.sha256)
        return {};
    return mp::get_map_text(mp::GetMap::other_release_gone, wanted, local, {}, 0, {});
}

void OaScreens::Parts::setup_offers(oa::app::SetupShown& shown) {
    if (!room.maps || runtime.war_room_launch_active)
        return;
    auto& lan = *runtime.lan;
    // The border above chat, the space under the map name, and the gap
    // between the two shortcuts are clear of the room's own controls.
    constexpr kit::Rect above{56, 241, 528, 21}, below{176, 440, 288, 23}, header{200, 2, 240, 18};
    const auto line = [&](kit::Rect place, std::string name, std::string text) {
        shown.offers.push_back({place, std::move(name), std::move(text)});
    };
    const auto offer = [&](kit::Rect place,
                           const std::string& name,
                           const std::string& text,
                           std::string caption,
                           bool bar,
                           uint64_t done,
                           uint64_t total) {
        constexpr int32_t action_width = 160;
        if (bar || !caption.empty()) {
            kit::Rect action{place.x, place.y, action_width, place.height};
            if (bar) {
                const int32_t amount =
                    total ? static_cast<int32_t>(
                                std::min(done, total) * kit::question_progress_whole / total
                            )
                          : 0;
                shown.offers.push_back({action, name + "-progress", {}, false, amount});
            } else {
                shown.offers.push_back({action, name, std::move(caption), true});
                runtime.setup_stops.push_back(
                    {"oa." + name, action.x, action.y, action.width, action.height}
                );
            }
            place.x += action.width;
            place.width -= action.width;
        }
        line(place, name + "-text", text);
    };
    if (shown.host) {
        const auto [player, name] = lan.waiting_for_mutators();
        if (!name.empty()) {
            shown.waiting = mp::start_reason({player, name});
            line(above, "mutators.waiting", shown.waiting);
        }
        return;
    }
    const auto* host = lan.host_loadout();
    if (!host)
        return;
    const bool need_map = lan.missing_pack();
    const bool need_set = lan.missing_mutators() && host->mutators;
    if (!need_map) {
        room.pack.reset();
        room.adding = false;
    }
    if (!need_set) {
        room.rows.clear();
        room.tracks.clear();
        room.retry = false;
    }
    if (!need_set && !need_map)
        return;
    if (!room.asked) {
        room.asked = true;
        start_offers();
        if (offers.running()) {
            refresh_offers();
            read_library();
        }
    }
    const std::string map = lan.host_info().map_name;
    const auto split = oa::data::map_pack::split_pack_map_name(map);
    if (need_map &&
        (!offers.running() || !host->map_pack || !split || host->map_pack->key != split->id)) {
        line(below, "get-map-text", told_with("*** You do not have {name}.", "{name}", map));
        room.pack.reset();
    }
    if (!offers.running()) {
        if (need_set && !host->mutators->mutators.empty()) {
            const auto& name = host->mutators->mutators.front().id;
            line(header, "get-mutators-ready", mp::guest_ready_line(name));
            line(
                above,
                "get-mutators-text",
                mp::get_mutators_text(mp::GetMutators::gone, name, 0, {}, {})
            );
        }
        return;
    }
    auto& service = offers.session().service();
    const auto items = offers.session().downloads().view();
    if (need_map && host->map_pack && split && host->map_pack->key == split->id) {
        const auto pack = mp::host_pack_of(*host->map_pack);
        if (!room.pack || pack.id != room.pack->id || pack.sha256 != room.pack->sha256) {
            room.download = 0;
            room.problem.clear();
            room.adding = false;
        }
        room.pack = pack;
        const auto local = packages::local_pack(room.maps->maps(), pack.id, pack.sha256);
        mp::Offer available;
        bool refreshing{};
        const auto snapshot = service.snapshot();
        if (snapshot) {
            if (const auto* listed = packages::map_offer(
                    *snapshot,
                    pack,
                    preferences,
                    !service.content_folder().empty(),
                    available,
                    refreshing
                )) {
                const auto* entry = packages::listed_map(*listed, map);
                const auto facts = library_facts();
                const auto verdict = oa::app::catalogue_map_verdict(
                    listed->supported_games,
                    listed->required_expansions,
                    entry ? std::span<const std::pair<std::string, bool>>(entry->compatible)
                          : std::span<const std::pair<std::string, bool>>{},
                    oa::platform::kingdoms().id,
                    facts.content.enabled,
                    {},
                    runtime.profile != nullptr
                );
                if (verdict.block != oa::app::MapListBlock::ask_files &&
                    verdict.block != oa::app::MapListBlock::playable)
                    available.unplayable = oa::app::map_list_explanation(verdict, "Kingdoms");
            }
        }
        uint64_t done{};
        bool running{};
        for (const auto& item : items) {
            if (item.item == room.download && item.state == content::DownloadState::failed)
                room.problem = content::failure_reason(item, interface_text);
            if (!packages::ended(item.state) && item.target.registry == pack.registry_id &&
                packages::same_key(item.target.key, pack.id)) {
                running = true;
                done = item.done;
            }
        }
        room.map_state =
            mp::get_map_state(map, room.pack, local, available, running, !room.problem.empty());
        const auto stage = room.map_state;
        if (room.adding && !layer->find("add-registry")) {
            room.adding = stage == mp::GetMap::downloading;
            if (stage == mp::GetMap::get)
                get_room_package("get-map");
            else if (
                room.adding && available.registry_known && !available.catalogue_loaded &&
                !refreshing && !room.refresh_asked
            ) {
                room.refresh_asked = true;
                service.refresh(content::RefreshReason::check_now, pack.registry_id);
            }
        }
        offer(
            need_set ? below : above,
            "get-map",
            mp::get_map_text(stage, pack, local, available, done, room.problem),
            mp::get_map_button_shown(stage) ? mp::get_map_caption() : std::string{},
            stage == mp::GetMap::downloading,
            done,
            available.bytes
        );
    }
    if (!need_set)
        return;
    room.rows = packages::mutator_rows(
        host->mutators->mutators,
        checks.installed.mutators,
        service,
        preferences,
        items,
        room.tracks,
        oa::platform::kingdoms().id
    );
    std::vector<mp::MutatorFetch> states;
    const mp::HostMutatorFetch* missing{};
    for (const auto& row : room.rows) {
        states.push_back(row.state);
        const bool lacks = row.state != mp::MutatorFetch::have;
        shown.card_items.push_back(
            {row.offer.name.empty() ? row.mutator.id : row.offer.name, lacks}
        );
        if (!missing && lacks)
            missing = &row;
    }
    if (!missing)
        return;
    const auto& item = *missing;
    const auto& name = item.offer.name.empty() ? item.mutator.id : item.offer.name;
    const auto stage = mp::get_mutators_state(states);
    const int32_t percent =
        item.offer.bytes
            ? static_cast<int32_t>(std::min(item.done, item.offer.bytes) * 100 / item.offer.bytes)
            : 0;
    auto text = mp::get_mutators_text(stage, name, percent, item.failure, item.offer.registry_name);
    if (text.empty())
        text = std::string(interface_text("Mutators:")) + " " + name;
    line(header, "get-mutators-ready", mp::guest_ready_line(name));
    offer(
        above,
        "get-mutators",
        text,
        mp::get_mutators_button_shown(stage) ? std::string(interface_text("GET MUTATORS"))
                                             : std::string{},
        stage == mp::GetMutators::downloading,
        item.done,
        item.offer.bytes
    );
}

void OaScreens::Parts::get_room_package(std::string_view control) {
    if (!offers.running() || !runtime.room_open())
        return;
    const auto queue = [this](auto registry, auto key, auto& why) {
        return queue_download(registry, key, content::DownloadReason::offered_in_lobby, why);
    };
    auto& service = offers.session().service();
    if (control == "get-mutators" && runtime.lan->missing_mutators()) {
        room.retry = true;
        packages::fetch_mutators(
            room.rows, service, preferences, room.tracks, queue, oa::platform::kingdoms().id
        );
    } else if (control == "get-map" && room.pack && runtime.lan->missing_pack()) {
        if (room.map_state == mp::GetMap::add_registry_first) {
            room.adding = true;
            room.refresh_asked = false;
            oa_layer::open_add_registry(registry_host(), room.pack->registry_url);
            return;
        }
        room.problem.clear();
        std::string why;
        if (const auto queued = packages::fetch_map(*room.pack, service, queue, why))
            room.download = *queued;
        else
            room.problem = std::string(interface_text(why));
    }
}

void OaScreens::Parts::offer_retry() {
    if (!room.retry || !runtime.room_open() || layer->modal_shown(false))
        return;
    for (const auto& row : room.rows) {
        if (row.state != mp::MutatorFetch::failed)
            continue;
        room.retry = false;
        picker::GetProgress progress;
        progress.name = row.offer.name.empty() ? row.mutator.id : row.offer.name;
        for (const auto& item : room.rows) {
            if (item.state != mp::MutatorFetch::have)
                ++progress.total;
            if (&item == &row)
                progress.index = progress.total;
        }
        progress.problem = interface_text(row.failure);
        auto asked = picker::get_mutators_question(progress, library_host.model.text);
        const auto retry = asked.primary_button;
        show(std::move(asked), "get-mutators", [this, retry](int32_t button) {
            if (button == retry)
                get_room_package("get-mutators");
        });
        break;
    }
}

void OaScreens::Parts::refresh_offers() {
    if (!offers.running())
        return;
    // Nobody asked for a run nobody watches to use the network.
    // A check that serves its own registry did.
    if (const auto facts = tour_facts(*runtime.launch);
        runtime.launch->check_first_run || (!facts.unattended && !facts.headless_check))
        offers.session().service().refresh(content::RefreshReason::library_opened);
}

void OaScreens::Parts::pump_offers() {
    if (!offers.running())
        return;
    const bool playing = in_match();
    const bool shown = layer->find(oa_layer::library_screen_name) != nullptr || tour != nullptr;
    pause_pictures = playing;
    if (!playing && !reading_pictures && pictures->waiting()) {
        reading_pictures = true;
        offers.session().service().run_on_worker([this](content::WorkerTools& tools) {
            try {
                pictures->fetch_waiting(tools.http, false);
            } catch (const std::exception& error) {
                std::cerr << "open-annihilation: library: " << error.what() << '\n';
            }
            reading_pictures = false;
        });
    }
    bool moved = offers.tick(current.developer_mode, playing);
    // A run nobody watches ends after so many frames, however fast it draws
    // them, so its lists and downloads arrive before the next one.
    if (shown && !playing && tour_facts(*runtime.launch).unattended) {
        const auto until = std::chrono::steady_clock::now() + offers_wait;
        while (offers.busy() && !oa::app::package_install::package_files_waiting() &&
               !offers.challenged() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            moved = offers.tick(current.developer_mode, playing) || moved;
        }
    }
    // A package that arrived is installed as the rows are read, and not
    // while a battle uses the player's files.
    const auto next = install::next_package_file();
    const bool waiting = !playing && installer.stage == Installer::Stage::idle && next &&
                         !arrivals.busy() && !changing &&
                         next->origin.kind == install::OriginKind::catalogue;
    if (waiting || (moved && (shown || main_marks_shown()))) {
        read_library();
    } else if (shown && pictures_seen != pictures->generation()) {
        // A picture changes no package facts. Keep the selection and scroll
        // and lay out the rows again without scanning the player's folders.
        pictures_seen = pictures->generation();
        pictures->apply(library_host.model.inputs);
        ++library_host.model_revision;
    }
    // The rows name the language in use, so they are read again after it.
    bool changed = false;
    for (const auto* kind : std::exchange(arrived_kinds, {}))
        changed = take_in(*kind) || changed;
    if (changed)
        read_library();
}

/// Uses the same installation id for packages and recordings.
static std::optional<std::string> install_id(std::string_view registry) {
    const auto request = game_switch::current_request();
    if (request.profile == nullptr)
        return std::nullopt;
    auto values = prefs::load(*request.profile);
    bool changed = false;
    auto id = content::ensure_install_id(values, registry, changed);
    if (changed)
        prefs::save(*request.profile, values);
    return id;
}

std::optional<uint64_t> OaScreens::Parts::queue_download(
    std::string_view source, std::string_view key, content::DownloadReason reason, std::string& why
) {
    return offers.session().queue(source, key, reason, install_id, &why);
}

bool OaScreens::Parts::download(const library::EntryId& entry, content::DownloadReason reason) {
    std::string why;
    if (queue_download(entry.registry, entry.key, reason, why))
        return true;
    show_failure(notice_of(
        std::string(interface_text("Couldn't download")),
        told_with("The download could not start: {reason}", "{reason}", interface_text(why))
    ));
    return false;
}

void OaScreens::Parts::ask_get_with(const library::Entry& entry) {
    const auto plan = library::get_plan(library_host.model, entry);
    if (!plan.blocked.empty() || plan.steps.size() < 2)
        return;
    std::vector<library::EntryId> steps;
    for (const auto& step : plan.steps)
        steps.push_back(step.id);
    auto asked = library::get_with_question(library_host.model, entry);
    const auto confirm = asked.primary_button;
    show(std::move(asked), library_id, [this, steps, confirm](int32_t button) {
        if (button != confirm)
            return;
        // What a mutator needs is queued before it.
        for (const auto& step : steps)
            if (!download(step, content::DownloadReason::install))
                return;
    });
}

void OaScreens::Parts::update(const library::EntryId& entry, bool answered) {
    const auto& model = library_host.model;
    const auto* found = library::find_entry(model, entry);
    if (found == nullptr || entry.registry.empty())
        return;
    if (found->id.kind == library::Kind::mod && found->installed != nullptr &&
        found->installed->playing) {
        const std::string name(library::entry_name(*found));
        show_failure(notice_of(
            told_with(library::words::question_title, "{name}", name),
            told_with(
                "You are playing {name}. Switch it off first with Switch off, then update it.",
                "{name}",
                name
            )
        ));
        return;
    }
    if (!answered && found->update != nullptr)
        if (const auto asked =
                library::update_question(*found, *found->update, false, model.text)) {
            ask_updates(*asked, {entry});
            return;
        }
    (void)download(entry, content::DownloadReason::update);
}

void OaScreens::Parts::ask_updates(
    const library::UpdateQuestion& asked, std::vector<library::EntryId> entries
) {
    auto prompt = library::update_prompt(asked, library_host.model.text);
    const auto confirm = prompt.primary_button;
    show(
        std::move(prompt),
        library_id,
        [this, entries = std::move(entries), confirm](int32_t button) {
            if (button == confirm)
                for (const auto& entry : entries)
                    update(entry, true);
        }
    );
}

bool OaScreens::Parts::act_on_offers(const library::ScreenResult& result) {
    if (!result.action || !offers.running())
        return false;
    auto& session = offers.session();
    const auto& id = result.entry;
    const auto* entry = library::find_entry(library_host.model, id);
    // The Registries tab says why a change was refused.
    const auto keep_registries = [this](oa::data::registry::Refusal refusal, std::string_view why) {
        offers.registries_notice = content::registries_refusal(refusal, why);
        read_library();
    };
    std::string why;
    switch (*result.action) {
    case library::Action::get:
        if (entry != nullptr && !id.registry.empty())
            (void)download(id, content::DownloadReason::install);
        return true;
    case library::Action::get_with:
        if (entry != nullptr)
            ask_get_with(*entry);
        return true;
    case library::Action::update:
        update(id, false);
        return true;
    case library::Action::update_all: {
        const auto all = library::update_all(library_host.model);
        for (const auto& each : all.at_once)
            update(each, false);
        if (all.question)
            ask_updates(*all.question, all.asking);
        return true;
    }
    case library::Action::cancel:
        session.cancel(id.registry, id.key);
        return true;
    case library::Action::retry:
        session.retry(id.registry, id.key);
        return true;
    case library::Action::check_now:
        session.service().refresh(content::RefreshReason::check_now);
        return true;
    case library::Action::refresh_registry:
        session.service().refresh(content::RefreshReason::check_now, result.registry);
        return true;
    case library::Action::set_registry: {
        const auto refused =
            session.service().set_registry_enabled(result.registry, result.registry_on, &why);
        keep_registries(refused, why);
        return true;
    }
    case library::Action::remove_registry: {
        const auto refused =
            result.mirror.empty()
                ? session.service().remove_registry(result.registry, &why)
                : session.service().remove_mirror(result.registry, result.mirror, &why);
        keep_registries(refused, why);
        return true;
    }
    case library::Action::add_registry:
    case library::Action::add_mirror: {
        auto host = registry_host();
        if (*result.action == library::Action::add_mirror)
            oa_layer::open_add_mirror(std::move(host), result.registry);
        else
            oa_layer::open_add_registry(std::move(host));
        return true;
    }
    case library::Action::homepage:
        if (entry != nullptr && entry->listing != nullptr)
            (void)oa::app::open_web_address(entry->listing->homepage.c_str());
        return true;
    default:
        return false;
    }
}

void OaScreens::Parts::show_challenge() {
    auto& games = library_host.model.inputs.games;
    oa_layer::ChallengeQueue queue;
    if (offers.running()) {
        auto& downloads = offers.session().downloads();
        queue.generation = [&downloads] { return downloads.generation(); };
        queue.items = [&downloads] { return downloads.view(); };
        queue.cancel = [&downloads](uint64_t item) { downloads.cancel(item); };
        queue.retry = [&downloads](uint64_t item) { downloads.retry(item); };
    }
    queue.press_demo = [this, &games](library::GameSlot demo) {
        (void)game_switch::press_game(demo, false, games);
        // The download goes on from here with the Library closed, too.
        read_library();
    };
    queue.open = [](const std::string& page) { (void)oa::app::open_web_address(page.c_str()); };
    queue.can_open = oa::app::web_address_available();
    if (const auto* opened = challenges.follow(*layer, std::move(queue), games, in_match()))
        boxes.push_back({opened, library_id});
}

// ---------------------------------------------------------------------------------------------
// The Library's recordings

std::filesystem::path OaScreens::Parts::recordings_root() const {
    return runtime.user_folder.empty()
               ? std::filesystem::path{}
               : runtime.user_folder / std::string(oa::app::recordings_folder_name);
}

content::ReplayAccess OaScreens::Parts::replay_access() {
    content::ReplayAccess source;
    source.game = oa::data::replays::ReplayGame::kingdoms;
    source.origin = replay_service;
    source.recordings = recordings_root();
    source.language = oa::data::languages::interface_language().tag;
    source.open = layer->find(oa_layer::library_screen_name) != nullptr;
    source.snapshot = [this] {
        return offers.running() ? offers.session().service().snapshot() : nullptr;
    };
    source.install = install_id;
    source.scan = [this] { scan_recordings(); };
    source.recognised = oa::kingdoms::session::recording::game_file::recognised;
    source.watch =
        [this](
            const std::string& relative, const fs::path&, const oa::data::replays::Replay& replay
        ) {
            // The answer can come after the Library has closed, with a battle
            // on screen. The recording is saved then and does not play.
            if (in_match() || layer->find(oa_layer::library_screen_name) == nullptr)
                return;
            watch_id = replay.path;
            watch_asked = relative;
            watch_asked_from.reset();
        };
    return source;
}

void OaScreens::Parts::offer_recordings(library::ReplayInputs& shown) {
    shown.resume_offered = true;
    shown.export_offered = true;
    shown.kingdoms_sharing = true;
    shown.core_prime_offered = !replay_service.empty() || !quiet_entry(runtime);
    if (shown.core_prime_offered) {
        sharing.publish_account(shown);
        replay_feed.publish(shown);
        for (auto& row : shown.core_rows) {
            if (const auto found = map_pictures.find(row.replay.map); found != map_pictures.end())
                row.picture = found->second;
        }
    } else {
        shown.share_available = false;
        shown.core_sign_in_offered = false;
    }
}

replay_shelf::Source OaScreens::Parts::recordings() {
    auto facts = library_facts();
    replay_shelf::Source source;
    source.recordings = std::move(facts.recordings);
    source.reader = std::move(facts.replay_reader);
    // Kingdoms removes no recording by itself.
    source.keep = oa::data::replays::KeepSpan::forever;
    source.context = this;
    source.row = [](void* context, library::ReplayRow& row) {
        const auto& pictures = static_cast<const Parts*>(context)->map_pictures;
        if (const auto found = pictures.find(row.replay.map);
            found != pictures.end() && !found->second.rgba.empty())
            row.picture = found->second;
        return replay_shelf::RowRead::left_out;
    };
    return source;
}

replay_shelf::ExportGame OaScreens::Parts::exporting() {
    replay_shelf::ExportGame game;
    game.maker = recording_export();
    game.refill = [this] { show_recordings(); };
    game.open_folder = [this](const std::filesystem::path& folder) { (void)open_folder(folder); };
    game.window = layer->engine().window(this);
    return game;
}

/// Moves an export on. A run without a window waits for its worker, as for a
/// read of the folder.
void OaScreens::Parts::step_export() {
    while (!runtime.window && replay_shelf::export_waits(library_host))
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if (library_host.model.export_dialog.open || replay_shelf::export_open(library_host))
        (void)replay_shelf::step_export(library_host, recordings(), exporting());
}

void OaScreens::Parts::show_recordings() {
    auto& shown = library_host.model.inputs.replays;
    auto source = recordings();
    // The rows alone need the setting, so the file is not read again each frame.
    source.recording_on = oa::app::replays_record_setting(
        prefs::load(runtime.preferences_file.value_or(prefs::default_file()))
    );
    replay_shelf::fill(library_host, source, shown);
    shown.open_file = oa_layer::has_key_file_dialog();
    offer_recordings(shown);
    library::update_replays(library_host.model);
    ++library_host.model_revision;
}

/// Returns a map's overview in its kingdom's colours, without its border.
///
/// @param map the overview the battle rooms show
/// @return the picture; empty when the map has none
library::MapPicture picture_of(const ui::screens_skirmish::Preview& map) {
    library::MapPicture picture;
    const auto& image = map.image;
    if (image.width == 0 || map.columns <= 0 || map.rows <= 0 ||
        image.palette_indices.size() < std::size_t{image.width} * image.height)
        return picture;
    // The overview's longer side is the map's.
    const auto longest = static_cast<uint32_t>(std::max(map.columns, map.rows));
    const auto fit = [longest](uint32_t size, int32_t extent) {
        return std::max(1U, size * static_cast<uint32_t>(extent) / longest);
    };
    picture.width = fit(image.width, map.columns);
    picture.height = fit(image.height, map.rows);
    picture.rgba.reserve(std::size_t{picture.width} * picture.height * 4);
    for (uint32_t y = 0; y < picture.height; ++y) {
        for (uint32_t x = 0; x < picture.width; ++x) {
            const auto colour =
                std::size_t{3} * image.palette_indices[std::size_t{y} * image.width + x];
            picture.rgba.insert(
                picture.rgba.end(),
                {map.colours[colour], map.colours[colour + 1], map.colours[colour + 2], 0xff}
            );
        }
    }
    return picture;
}

/// Reads the overview of one map the list shows, the selected recording's
/// first. Each call reads one, so a long list opens at once.
///
/// @param list what the Library's screen draws
void OaScreens::Parts::pump_map_pictures(const kit::DisplayList& list) {
    auto& model = library_host.model;
    if (model.tab != library::Tab::replays || !runtime.store)
        return;
    std::string wanted;
    const auto want = [&](const library::ReplayRow& row) {
        if (wanted.empty() && !map_pictures.contains(row.replay.map))
            wanted = row.replay.map;
    };
    if (const auto* selected = library::selected_replay(model))
        want(*selected);
    const auto& rows = library::shown_replay_rows(model);
    for (const std::size_t place : library::replay_places_shown(model, list)) {
        if (place < model.replays.visible.size())
            want(rows[model.replays.visible[place]]);
    }
    if (wanted.empty())
        return;
    ui::screens_skirmish::Preview map;
    map.read(*runtime.store, wanted, runtime.played_side());
    map_pictures.emplace(std::move(wanted), picture_of(map));
    show_recordings();
}

void OaScreens::Parts::scan_recordings() {
    const auto source = recordings();
    if (source.recordings.empty() || !replay_shelf::scan(library_host, source))
        return;
    // A run without a window draws its frames as fast as it can, so the read
    // ends before its next one and every run lists the same rows.
    while (!runtime.window && replay_shelf::reading(library_host)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        (void)replay_shelf::pump(library_host, source);
    }
    show_recordings();
}

bool OaScreens::Parts::pump_recordings() {
    if (!library_host.replays || !replay_shelf::pump(library_host, recordings()))
        return false;
    show_recordings();
    land_on_watched();
    return true;
}

void OaScreens::Parts::land_on_watched() {
    if (landing.empty() || library_host.model.inputs.replays.reading)
        return;
    const std::string path = std::exchange(landing, {});
    // The recording a relay log became stays kept as the log was.
    if (std::exchange(watched_kept, false) &&
        replay_shelf::keep(library_host, recordings(), {path}, true))
        show_recordings();
    auto& model = library_host.model;
    library::land_on_replay(model, path);
    if (std::string problem = std::exchange(landing_problem, {}); !problem.empty())
        library::refuse_replay(model, path, std::move(problem));
    ++library_host.model_revision;
}

/// Asks for a recording with the system's dialog, and has the shelf's worker
/// copy it into Recordings.
void OaScreens::Parts::choose_recording() {
    // A relay log is not offered: it is joined to the other logs beside it.
    if (recordings().recordings.empty())
        return;
    if (const auto file = replay_shelf::pick_recording(
            layer->engine().window(this), false, library_host.model.text, "tkd"
        ))
        import_recording(*file);
}

void OaScreens::Parts::import_recording(const fs::path& path) {
    const auto source = recordings();
    if (!replay_shelf::ask_import(library_host, source.recordings, path, source.reader))
        show_imported(oa::data::replays::import_replay(source.recordings, path, &source.reader));
}

/// Takes the copy the worker made of the recording the player chose.
void OaScreens::Parts::take_recording() {
    auto taken = replay_shelf::take_import(library_host, false);
    // As for a read of the folder, a run without a window waits for its end.
    while (!runtime.window && taken.busy) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        taken = replay_shelf::take_import(library_host, false);
    }
    if (taken.done)
        show_imported(*taken.done);
}

/// Shows a recording opened from outside once it is in the folder, and says
/// what became of it.
///
/// @param result the import
void OaScreens::Parts::show_imported(const oa::data::replays::ImportResult& result) {
    if (!replay_source.empty()) {
        oa::app::release_brought_file(replay_source, replay_copy);
        replay_source.clear();
        if (result.ok)
            (void)open_recordings({}, {});
    }
    if (result.ok) {
        landing = result.path;
        watched_kept = false;
        scan_recordings();
        land_on_watched();
    }
    if (std::string told = replay_shelf::import_sentence(result); !told.empty()) {
        layer->show_replay_notice(std::move(told));
        boxes.push_back({layer->top(), "replay-import"});
    }
}

bool OaScreens::Parts::act_on_recordings(const library::ScreenResult& result) {
    if (!result.action)
        return false;
    if (replay_shelf::act_on_export(library_host, recordings(), exporting(), result))
        return true;
    switch (*result.action) {
    case library::Action::browse_core_prime:
        library::set_replay_source(library_host.model, library::ReplaySource::core_prime);
        ++library_host.model_revision;
        return true;
    case library::Action::sign_in:
    case library::Action::submit_sign_in:
    case library::Action::sign_out:
    case library::Action::share_replay:
    case library::Action::submit_share:
    case library::Action::open_shared_replay:
    case library::Action::cancel_sign_in:
    case library::Action::cancel_share: {
        const auto source = replay_access();
        const auto id = sharing.take_share_action(
            library_host, result, {source.game, source.origin, source.recordings, source.recognised}
        );
        if (!id.empty())
            replay_feed.open(source, id);
        return true;
    }
    case library::Action::download_replay:
        replay_feed.download(replay_access(), result.replay, false);
        return true;
    case library::Action::watch_replay:
    case library::Action::watch_from:
        if (library_host.model.replays.source == library::ReplaySource::core_prime) {
            replay_feed.download(replay_access(), result.replay, true);
            return true;
        }
        // The battle starts once the layer has finished with this press.
        watch_asked = result.replay;
        watch_asked_from =
            *result.action == library::Action::watch_from ? result.watch_from : std::nullopt;
        return true;
    case library::Action::keep_replays:
        if (replay_shelf::keep(library_host, recordings(), result.replays, result.keep))
            show_recordings();
        return true;
    case library::Action::delete_replays:
        ask_delete(result.replays);
        return true;
    case library::Action::open_replay_folder:
        if (const auto file = replay_shelf::replay_file(recordings_root(), result.replay))
            (void)open_folder(file->parent_path());
        return true;
    case library::Action::open_replay_file:
        choose_recording();
        return true;
    case library::Action::turn_on_recording: {
        const auto file = runtime.preferences_file.value_or(prefs::default_file());
        auto values = prefs::load(file);
        const std::string setting(oa::app::replays_record_preference);
        values[setting] = "on";
        prefs::save(file, values);
        preferences[setting] = stored_preferences[setting] = "on";
        show_recordings();
        return true;
    }
    default:
        return false;
    }
}

void OaScreens::Parts::ask_delete(const std::vector<std::string>& paths) {
    if (paths.empty())
        return;
    kit::Question asked =
        library::delete_replays_question(library_host.model, oa::platform::system_has_trash());
    const auto confirm =
        std::find_if(asked.buttons.begin(), asked.buttons.end(), [](const auto& button) {
            return button.id == library::delete_replays_button_id;
        });
    const auto place = static_cast<int32_t>(confirm - asked.buttons.begin());
    show(std::move(asked), library_id, [this, place, paths](int32_t button) {
        if (button != place)
            return;
        const auto removed = replay_shelf::remove(library_host, recordings(), paths);
        show_recordings();
        auto& model = library_host.model;
        model.replays.delete_failure =
            library::trash_failure_note(model.text, removed.stayed, removed.reason);
    });
}

void OaScreens::Parts::left_recording(
    const std::filesystem::path& watched, const WatchedPlace& place
) {
    const auto source = recordings();
    const auto path = replay_shelf::path_below(source.recordings, watched);
    if (path && (place.finished || place.tick != 0))
        (void)replay_shelf::store_watched_place(
            library_host, source, *path, place.tick, place.finished
        );
}

void OaScreens::Parts::watch(const std::string& path, std::optional<uint32_t> from) {
    auto& model = library_host.model;
    const std::string id = std::exchange(watch_id, {});
    const auto* row = library::find_replay(model, id.empty() ? path : id);
    const auto file = replay_shelf::replay_file(recordings_root(), path);
    if ((row == nullptr && id.empty()) || !file)
        return;
    watched_kept = row && row->replay.kept;
    std::string problem = watch_recording(runtime, *file, from);
    if (problem.empty()) {
        // Nothing of the Library stays over the battle.
        if (const auto* open = layer->find(oa_layer::library_screen_name))
            layer->close(open);
        return;
    }
    runtime.pending.push_back(problem);
    library::refuse_replay(model, id.empty() ? path : id, std::move(problem));
    ++library_host.model_revision;
}

bool OaScreens::Parts::open_recordings(const std::filesystem::path& watched, std::string problem) {
    landing.clear();
    if (const auto below = replay_shelf::path_below(recordings_root(), watched)) {
        landing = *below;
        landing_problem = std::move(problem);
    }
    oa_layer::open_library(&library_host, library::Tab::replays);
    if (layer->find(oa_layer::library_screen_name) == nullptr) {
        landing.clear();
        return false;
    }
    land_on_watched();
    return true;
}

// ---------------------------------------------------------------------------------------------
// Notices and questions

void OaScreens::Parts::show(
    kit::Question asked, const char* id, std::function<void(int32_t)> answered
) {
    oa_layer::QuestionScreen::Host host;
    host.answer = [this, answered = std::move(answered)](int32_t button) {
        if (answered)
            answered(button);
        // A question that switches games stays until this one closes.
        return !switching;
    };
    push_question(std::move(asked), id, std::move(host));
}

oa_layer::QuestionScreen* OaScreens::Parts::push_question(
    kit::Question asked, const char* id, oa_layer::QuestionScreen::Host host
) {
    // The next question can reuse this address before the next frame.
    host.closed = [this](const oa_layer::QuestionScreen& leaving) {
        if (installer.prompt == &leaving) {
            installer.prompt = nullptr;
            installer.set_aside();
        }
        std::erase_if(boxes, [&leaving](const Box& box) { return box.screen == &leaving; });
    };
    auto screen = std::make_unique<oa_layer::QuestionScreen>(
        *layer, layer->view().game_screen, std::move(asked), std::move(host)
    );
    screen->show_on_any_menu();
    screen->show_over_match();
    auto* shown = screen.get();
    boxes.push_back({shown, id});
    layer->push(std::move(screen));
    return shown;
}

void OaScreens::Parts::ask_switch() {
    auto asked =
        library::switch_game_question(library::GameSlot::totala, true, library_host.model.text);
    const auto confirm = asked.primary_button;
    show(std::move(asked), "oa_confirm_switch", [this, confirm](int32_t button) {
        if (button == confirm)
            switching = game_switch::press_game(
                library::GameSlot::totala, in_match(), game_switch::current_games()
            );
    });
}

const char* OaScreens::Parts::box_id(const oa_layer::LayerScreen* screen) const {
    for (const Box& box : boxes)
        if (box.screen == screen)
            return box.id;
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// What the screens ask of the game

void OaScreens::Parts::act(Action action) {
    if (action == Action::open_settings)
        (void)open_settings();
    else if (action == Action::open_library)
        oa_layer::open_library(&library_host, std::nullopt);
}

oa::app::FolderOpening OaScreens::Parts::open_folder(const std::filesystem::path& folder) const {
    // A run without a window opens nothing on the system, unless it brings
    // an opener of its own.
    if (runtime.opener != nullptr)
        return oa::app::open_folder(*runtime.opener, folder);
    return runtime.window ? oa::app::open_folder(oa::app::system_folder_opener(), folder)
                          : oa::app::FolderOpening{};
}

void OaScreens::Parts::show_player_folder(const char* name) const {
    if (const auto* files = game_switch::current_request().files; files != nullptr)
        (void)open_folder(*files / "Kingdoms" / name);
}

void OaScreens::Parts::choose_folder(game_switch::GameShown game) {
    const auto& hooks = game_switch::switch_hooks();
    if (hooks.choose_folder == nullptr || in_match() ||
        game_switch::current_request().command_line_chose)
        return;
    std::string problem;
    std::string selected = hooks.choose_folder(hooks.context, game, problem);
    if (!selected.empty()) {
        if (game == game_switch::GameShown::kingdoms) {
            switching = true;
            return;
        }
        close_settings();
        details.other = std::move(selected);
        game_switch::switch_hooks().request.both_installed = true;
    } else if (!problem.empty()) {
        close_settings();
        show(
            notice_of(std::string(interface_text("Cannot use this folder")), std::move(problem)),
            "oa_box_folder_error",
            {}
        );
    }
}

void OaScreens::Parts::follow_requests() {
    using settings::PageRequest;
    switch (pages.take_request()) {
    case PageRequest::none:
        break;
    case PageRequest::library:
        close_settings();
        act(Action::open_library);
        break;
    case PageRequest::play:
        close_settings();
        ask_switch();
        break;
    case PageRequest::installed:
        (void)open_folder(runtime.folder);
        break;
    case PageRequest::other:
        if (const auto* other = game_switch::current_request().ta_folder; other != nullptr)
            (void)open_folder(*other);
        break;
    case PageRequest::mods:
        show_player_folder("Mods");
        break;
    case PageRequest::recordings:
        show_player_folder("Recordings");
        break;
    case PageRequest::change:
        choose_folder(game_switch::GameShown::kingdoms);
        break;
    case PageRequest::change_ta:
        choose_folder(game_switch::GameShown::totala);
        break;
    case PageRequest::keys:
        close_settings();
        open_key_bindings(runtime);
        break;
    case PageRequest::atlas:
        open_darien_atlas(runtime);
        break;
    }
    std::erase_if(boxes, [this](const Box& box) {
        return !layer->holds(box.screen) && !layer->queued(box.screen);
    });
    if (unreported != nullptr && layer->holds(unreported))
        report_notice(*std::exchange(unreported, nullptr));
    if (tour != nullptr && !layer->holds(tour))
        tour = nullptr;
    if (!watch_asked.empty())
        watch(std::exchange(watch_asked, {}), std::exchange(watch_asked_from, {}));
    // The main menu's place ends with the last screen that opened over a panel.
    if (over_panel && layer->find(settings_screen_name) == nullptr &&
        layer->find(oa_layer::library_screen_name) == nullptr)
        over_panel = false;
}

void OaScreens::Parts::mark_focus(bool choose_first) {
    // A battle starts on its own menu. Only the main menu starts on Library.
    if (choose_first && marks.menu().kingdoms_main_menu && !pill_focused &&
        marks.menu().focus < 0 && layer->always_show_focus())
        (void)marks.key(kit::Key::right);
    auto& buttons = layer->front_buttons();
    buttons.button_hovered = marks.focused(Action::open_library);
    buttons.settings_hovered = marks.focused(Action::open_settings);
    layer->focus_match_button(marks.in_battle() && marks.focused(Action::open_settings));
}

OaScreens::Parts::Parts(Runtime& run, MenuMarks& buttons, settings::GameDetails& installed)
    : runtime(run), marks(buttons), details(installed), screen_keys(run) {
    // As a run without settings of its own reads them (read_kingdoms_settings).
    current.look = graphics::Look::modern;
    host_library();
    servers.emplace(settings_host());
    layer = std::make_unique<oa_layer::OaLayer>(game_surface(), engine_services());
    library_host.layer = layer.get();
}

OaScreens::Parts::~Parts() {
    pause_pictures = true;
    if (!replay_source.empty()) {
        library_host.replays.reset();
        oa::app::release_brought_file(replay_source, replay_copy);
    }
    if (runtime.window)
        runtime.window->draw_over({});
}

// ---------------------------------------------------------------------------------------------
// The screens as the run uses them

OaScreens::OaScreens(Runtime& runtime)
    : parts_(std::make_unique<Parts>(runtime, marks, details)), layer_(parts_->layer.get()) {
}

OaScreens::~OaScreens() = default;

void OaScreens::open_menu(const char* menu, kit::Point shift) {
    // Raise Settings from the line of Resume to just below Options.
    constexpr int32_t settings_top = 188;
    if (parts_->runtime.battle && game_switch::f2_menu(menu))
        shift.y -= settings_top - options_bottom;
    marks.open(menu, shift);
    parts_->switching = false;
    if (layer_->settings_dialog() == nullptr)
        parts_->read_settings();
    // The Library's button counts what the player added.
    if (marks.menu().kingdoms_main_menu && game_switch::current_request().files != nullptr) {
        // The button counts cached updates while the registries check for new ones.
        if (parts_->runtime.launch != nullptr && !tour_facts(*parts_->runtime.launch).unattended)
            parts_->start_offers();
        auto* kept = game_switch::switch_hooks().library_return;
        if (kept && *kept) {
            auto& host = parts_->library_host;
            oa_layer::open_library(&host, (*kept)->tab);
            if (layer_->find(oa_layer::library_screen_name))
                (*kept)->restore(host.model, host.state);
            kept->reset();
        } else {
            parts_->read_library();
        }
    }
    layer_->note_family_opened();
    parts_->mark_focus();
}

void OaScreens::bind_window() {
    WindowLayer over;
    over.context = parts_.get();
    over.present = [](void* context, const SDL_FRect& picture) {
        const Parts& parts = Parts::of(context);
        parts.layer->present(parts.in_match() ? nullptr : &picture);
        if ((parts.main_marks_shown() || parts.game_menu_shown()) &&
            !parts.layer->modal_shown(parts.in_match()) && parts.layer->always_show_focus())
            parts.layer->present_family_ring();
    };
    over.drop = [](void* context) noexcept {
        auto& layer = *Parts::of(context).layer;
        layer.destroy_textures();
        layer.front_buttons().release_textures();
    };
    parts_->runtime.window->draw_over(over);
}

void OaScreens::release_pictures() {
    layer_->front_buttons().icons = {};
}

bool OaScreens::modal() const {
    return layer_->modal_shown(parts_->in_match());
}

bool OaScreens::over_frame() const {
    if (!parts_->runtime.window)
        return false;
    return parts_->covers_frame() || overlay_shown() || parts_->pill_shown() ||
           (parts_->main_marks_shown() && layer_->always_show_focus());
}

bool OaScreens::cursor_over_layer() const {
    return over_frame() &&
           (parts_->covers_frame() || layer_->covers_pointer(parts_->pointer_x, parts_->pointer_y));
}

oa_layer::SetupPointed OaScreens::pointed_setup_button() const {
    return oa_layer::setup_button_pointed(*layer_);
}

bool OaScreens::overlay_shown() const {
    return parts_->overlay_shown();
}

std::string OaScreens::screen_id() const {
    const auto* top = layer_->top();
    if (top == nullptr || !modal())
        return marks.name();
    if (const char* id = parts_->box_id(top); id != nullptr)
        return id;
    return "oa_" + std::string(top->name());
}

void OaScreens::list_controls(std::vector<oa::app::AutomationControl>& controls) const {
    layer_->automation_controls(controls);
    // The menu's keys, its pad and its pointer rest on a button through the marks.
    const Action library = marks.in_battle() ? Action::open_settings : Action::open_library;
    for (auto& control : controls) {
        if (control.hidden || !control.dialog.empty())
            continue;
        if ((control.name == "oa.button" && marks.focused(library)) ||
            (control.name == oa_layer::OaLayer::settings_button_name &&
             marks.focused(Action::open_settings)))
            control.holds_focus = control.focused = control.focus_shown = true;
    }
}

std::string OaScreens::screen_line() const {
    std::string line = screen_id();
    if (line != library_id)
        return line;
    if (parts_->in_match())
        line += " Switch games from the main menu.";
    else if (game_switch::current_request().command_line_chose)
        line += " The command line chose this run's game.";
    return line;
}

std::optional<bool> OaScreens::take_first(const MenuEvent& event) {
    Parts& parts = *parts_;
    parts.touch = parts.touch || event.finger;
    parts.pad = parts.pad || event.kind == MenuEvent::Kind::pad;
    if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press)
        parts.finger = event.finger;
    if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release) {
        const auto at = parts.input_of(event);
        parts.menu_pointer = {event.x, event.y};
        parts.pointer_x = at.x;
        parts.pointer_y = at.y;
    }
    const bool key = event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up;
    // A press that is no repeat follows a release, also one that never came,
    // so a key that closed a screen is not taken twice.
    const auto let_go = [&parts](MenuEvent held) {
        held.kind = MenuEvent::Kind::key_up;
        std::ignore = parts.layer->take_input(parts.input_of(held));
    };
    // Escape held in a key editor prompt closes nothing under that prompt.
    if (key && oa_layer::take_held_editor_escape(
                   *parts.layer,
                   static_cast<uint32_t>(event.key),
                   event.kind == MenuEvent::Kind::key,
                   event.repeat,
                   parts.escape_held_in_editor_prompt
               ))
        return false;
    if (event.kind == MenuEvent::Kind::key && !event.repeat)
        let_go(event);
    parts.held_modifiers = parts.modifiers_of(event);
    if (!oa_layer::key_editor_capturing(*parts.layer)) {
        parts.screen_keys.take(event, parts.key_contexts());
    } else if (event.kind == MenuEvent::Kind::key_up) {
        // The layer gives a screen no released key, and the capture waits for them.
        oa_layer::key_editor_key_up(
            *parts.layer,
            static_cast<uint32_t>(event.key),
            parts.held_modifiers,
            event.repeat,
            event.scancode
        );
    }
    if (!modal()) {
        if ((key && parts.take_overlay_key()) || parts.take_overlay_pointer(event)) {
            parts.follow_requests();
            return true;
        }
        // The buttons over a battle room are the layer's own.
        const bool on_buttons =
            !setup_buttons(parts.runtime).empty() &&
            (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
             event.kind == MenuEvent::Kind::release);
        // The update pill stands on the main menu, which goes on under it.
        const bool on_pill = parts.pill_shown() && (event.kind == MenuEvent::Kind::move ||
                                                    event.kind == MenuEvent::Kind::press ||
                                                    event.kind == MenuEvent::Kind::release);
        if ((!key && !on_buttons && !on_pill) || !parts.layer->take_input(parts.input_of(event)))
            return std::nullopt;
        parts.follow_requests();
        return true;
    }
    if (event.kind == MenuEvent::Kind::pad) {
        const auto pressed = kit_key_of(event, false);
        if (event.released || !pressed)
            return false;
        using PadAction = oa::ui::pad_controls::Action;
        const auto action =
            pad_menus::action_of(event.key, {.left_handed = parts.current.pad_left_handed});
        if ((action == PadAction::focus_next || action == PadAction::focus_previous) &&
            parts.layer->take_pad_action(action)) {
            parts.follow_requests();
            return true;
        }
        // A button is pressed and let go at once, so no key stays latched.
        static constexpr auto key_code = [](kit::Key named) -> int32_t {
            switch (named) {
            case kit::Key::enter:
                return menu_keys::enter;
            case kit::Key::escape:
                return menu_keys::escape;
            case kit::Key::up:
                return menu_keys::up;
            case kit::Key::down:
                return menu_keys::down;
            case kit::Key::left:
                return menu_keys::left;
            default:
                return menu_keys::right;
            }
        };
        MenuEvent stroke;
        stroke.kind = MenuEvent::Kind::key;
        stroke.key = key_code(*pressed);
        // Back can cancel a question even when keyboard Escape cannot.
        if (*pressed != kit::Key::escape ||
            !parts.layer->take_pad_action(oa::ui::pad_controls::Action::back)) {
            let_go(stroke);
            (void)parts.layer->take_input(parts.input_of(stroke));
            let_go(stroke);
        }
    } else if (
        event.kind == MenuEvent::Kind::accept_exit || event.kind == MenuEvent::Kind::decline_exit ||
        event.kind == MenuEvent::Kind::battle_menu
    ) {
        return std::nullopt;
    } else {
        const bool back = event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape &&
                          (parts.layer->top()->name().starts_with("expansion-") ||
                           screen_id() == OaScreens::close_question);
        if (!back || !parts.layer->take_pad_action(oa::ui::pad_controls::Action::back))
            (void)parts.layer->take_input(parts.input_of(event));
    }
    parts.follow_requests();
    if (!modal()) {
        if (!parts.in_match())
            marks.screen_closed(parts.menu_pointer.x, parts.menu_pointer.y);
        parts.layer->note_family_opened();
        parts.mark_focus();
    }
    return true;
}

bool OaScreens::take_pad_action(oa::ui::pad_controls::Action action) {
    using oa::ui::pad_controls::Action;
    Parts& parts = *parts_;
    if (action == Action::none || !parts.battle_played())
        return false;
    if (action == Action::keys_overlay)
        parts.toggle_overlay();
    else if (!parts.layer->take_pad_action(action))
        return false;
    parts.follow_requests();
    return true;
}

bool OaScreens::hover(const MenuEvent& event) {
    Parts& parts = *parts_;
    const bool in_match = parts.in_match();
    if (in_match) {
        const auto input = parts.input_of(event);
        (void)parts.layer->take_input(input);
        // Use the fitted square's edge for its hint as well as its presses.
        if (parts.runtime.battle && !parts.layer->covers_pointer(input.x, input.y)) {
            const bool moved = marks.focused(Action::open_settings);
            marks.leave();
            parts.mark_focus();
            return moved;
        }
    }
    if (!in_match && !parts.main_marks_shown())
        return false;
    // The pointer takes the focus from the pill as it does from the buttons.
    if (const auto& updates = game_switch::switch_hooks().updates;
        std::exchange(parts.pill_focused, false) && updates.focus_pill != nullptr)
        (void)updates.focus_pill(updates.context, false);
    const bool moved = marks.point(event.x, event.y);
    parts.mark_focus();
    return moved;
}

bool OaScreens::take(const MenuEvent& event) {
    Parts& parts = *parts_;
    const bool pointer =
        event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release;
    if (pointer && parts.in_match()) {
        const bool taken = parts.layer->take_input(parts.input_of(event));
        parts.follow_requests();
        // The battle menu has its keys back once Settings closes.
        if (modal())
            marks.leave();
        parts.mark_focus();
        return taken;
    }
    if (pointer) {
        if (!parts.main_marks_shown())
            return false;
        auto& buttons = parts.layer->front_buttons();
        const auto answer = buttons.take_input(parts.input_of(event));
        marks.point(event.x, event.y);
        parts.mark_focus();
        if (answer == oa_layer::FrontButtonAnswer::open_settings)
            parts.act(Action::open_settings);
        else if (answer == oa_layer::FrontButtonAnswer::open_library)
            parts.act(Action::open_library);
        return answer != oa_layer::FrontButtonAnswer::none;
    }
    if (event.kind == MenuEvent::Kind::key && event.key == menu_keys::settings)
        return event.settings_shortcut && open_settings();
    if (event.released || (!parts.in_match() && !parts.main_marks_shown()))
        return false;
    const auto key = kit_key_of(event, event.shift);
    if (!key)
        return false;
    if (parts.take_pill_key(*key))
        return true;
    // Escape belongs to the menu. The battle's vertical walk leaves Settings.
    if ((*key == kit::Key::escape && layer_->always_show_focus()) ||
        (marks.in_battle() && (*key == kit::Key::up || *key == kit::Key::down ||
                               *key == kit::Key::tab || *key == kit::Key::back_tab)))
        marks.leave();
    const auto answer = marks.key(*key);
    parts.mark_focus(false);
    parts.act(answer.action);
    return answer.taken;
}

// The checks run over the connection panel. A question owns the input until
// the player answers it. Work which opens another window starts next frame.
namespace {
using game_switch::EntryAction;
using game_switch::EntryResult;
} // namespace

void OaScreens::Parts::entry_question(
    const char* id,
    oa::app::EntryQuestionLook look,
    std::function<void()> accept,
    std::function<void()> cancel
) {
    entry_step = Entry::asking;
    kit::Question question;
    question.word = id;
    question.title = "Open Annihilation";
    question.lead = look.paragraph;
    question.buttons = {
        {look.primary_label, true, look.primary_id}, {look.cancel_label, false, look.cancel_id}
    };
    question.cancel_button = 1;
    show(
        std::move(question),
        id,
        [this, accept = std::move(accept), cancel = std::move(cancel)](int32_t button) {
            entry_step = Entry::idle;
            if (button == 0)
                accept();
            else if (cancel)
                cancel();
        }
    );
}

void OaScreens::Parts::entry_work(Entry step, const char* id, std::string line, int32_t percent) {
    const int32_t bar = percent < 0 ? -1 : percent * kit::question_progress_whole / 100;
    if (auto* screen = static_cast<oa_layer::QuestionScreen*>(layer->find(id))) {
        auto& question = screen->question();
        if (question.lead != line || question.progress != bar) {
            question.lead = std::move(line);
            question.progress = bar;
            screen->changed(false);
        }
        return;
    }
    entry_step = step;
    kit::Question question;
    question.word = id;
    question.title = "Open Annihilation";
    question.lead = std::move(line);
    question.progress = bar;
    question.buttons.push_back({entry_ask.cancel_label, false, "cancel"});
    show(std::move(question), id, [this](int32_t) {
        if (entry_step == Entry::files)
            check_files(EntryAction::cancel);
        else if (entry_step == Entry::feed || entry_step == Entry::download)
            check_release(EntryAction::cancel);
        if (entry_step == Entry::package)
            offers.session().downloads().cancel(entry_download);
        entry_step = Entry::idle;
    });
}

void OaScreens::begin_online_entry() {
    auto& parts = *parts_;
    auto& runtime = parts.runtime;
    if (parts.entry_step != Parts::Entry::idle)
        return;
    parts.read_preferences();
    parts.entry_ask = oa::app::entry_prompts(interface_text);
    auto& entry_ask = parts.entry_ask;
    entry_ask.quiet = quiet_entry(runtime);
    entry_ask.own_check = own_check_run(runtime);
    entry_ask.key = content::war_room_package;
    entry_ask.progress = interface_text("Fetching the Boneyards… {percent}%");
    const auto way = entry_ask.quiet ? oa::app::EntryWay::quiet : oa::app::EntryWay::player;
    const bool mod = oa::app::chosen_mod(runtime.profile != nullptr, !runtime.mod_folder.empty());
    if (mod || !runtime.mod_file.empty()) {
        const auto words =
            runtime.launch ? runtime.launch->command_words : std::span<const std::string>{};
        const bool command = !runtime.mod_file.empty() ||
                             std::ranges::find(words, "--mod-dir") != words.end() ||
                             std::ranges::find(words, "--mod") != words.end();
        std::string name = runtime.profile ? runtime.profile->name : std::string{};
        if (name.empty() && runtime.profile)
            name = runtime.profile->id;
        if (name.empty())
            name = oa::platform::path_to_utf8(runtime.mod_folder.filename());
        oa::app::set_entry_mod(
            entry_ask,
            oa::app::decide_mod_entry(oa::app::PlayedMod::foreign, way, command),
            oa::platform::path_to_utf8(runtime.mod_folder),
            name,
            "The Boneyards plays Kingdoms without mods. Switch {mod} off and enter the Boneyards?",
            interface_text
        );
        if (entry_ask.mod_command_line || entry_ask.quiet) {
            if (entry_ask.quiet)
                std::cerr << "open-annihilation: entry: stopped: " << entry_ask.mod_question
                          << '\n';
            else
                notice_now("expansion-command", "Open Annihilation", entry_ask.mod_question);
            return;
        }
    }
    const auto checks = oa::app::read_online_checks(parts.preferences);
    const auto services = oa::app::services_to_confirm(
        checks, {}, way, entry_ask, {}, [&runtime](const std::string& question) {
            runtime.pending.emplace_back(
                "open-annihilation: entry: a player would be asked: " + question
            );
        }
    );
    if (services) {
        parts.entry_question(
            "expansion-services",
            oa::app::entry_question(oa::app::EntryQuestion::services, entry_ask, {}),
            [&parts] {
                const auto& hooks = game_switch::switch_hooks();
                auto chosen = parts.current;
                if (chosen.update_check == graphics::UpdateCheck::never)
                    chosen.update_check = graphics::UpdateCheck::automatically;
                if (chosen.content_check == graphics::ContentCheck::never)
                    chosen.content_check = graphics::ContentCheck::automatically;
                if (hooks.accept_settings)
                    hooks.accept_settings(hooks.context, chosen, false);
                oa::app::turn_on_online_checks(parts.preferences);
                parts.write_preferences();
                parts.read_settings();
                parts.check_files(EntryAction::check);
            }
        );
        return;
    }
    parts.check_files(EntryAction::check);
}

void OaScreens::Parts::check_files(EntryAction action) {
    const auto& files = game_switch::switch_hooks().game_content;
    std::optional<game_switch::GameFileProblem> problem{std::in_place};
    if (entry_ask.quiet && files.entry_files)
        problem = files.entry_files(files.context, runtime.folder, true);
    else if (!entry_ask.quiet && files.follow_entry_files)
        problem = files.follow_entry_files(files.context, runtime.folder, action);
    if (action == EntryAction::cancel)
        return;
    if (!problem) {
        entry_work(
            Entry::files,
            "expansion-check-files",
            std::string(interface_text("Checking Kingdoms' files…"))
        );
        return;
    }
    if (const auto* screen = layer->find("expansion-check-files"))
        layer->close(screen);
    if (!problem->file.empty()) {
        std::cerr << "open-annihilation: entry: stopped: " << problem->sentence << '\n';
        if (!entry_ask.quiet)
            entry_question(
                "expansion-files",
                {{},
                 problem->sentence,
                 std::string(interface_text("Repair…")),
                 "repair",
                 entry_ask.cancel_label,
                 "cancel"},
                [this] { entry_step = Entry::repair; }
            );
        return;
    }
    if (entry_ask.quiet)
        consider_entry_mod();
    else
        check_release(EntryAction::check);
}

void OaScreens::Parts::check_release(EntryAction action) {
    const auto& updates = game_switch::switch_hooks().updates;
    const auto result = updates.entry ? updates.entry(updates.context, action)
                                      : game_switch::EntryUpdate{EntryResult::failed};
    if (result.result == EntryResult::waiting) {
        entry_work(
            Entry::feed,
            "expansion-check-feed",
            std::string(interface_text("Checking for a newer Open Annihilation…"))
        );
        return;
    }
    if (result.result == EntryResult::downloading) {
        entry_work(Entry::download, "expansion-updating", result.text, result.percent);
        return;
    }
    if (action != EntryAction::cancel) {
        if (const auto* screen = layer->find(
                entry_step == Entry::download ? "expansion-updating" : "expansion-check-feed"
            ))
            layer->close(screen);
    }
    entry_step = Entry::idle;
    switch (result.result) {
    case EntryResult::current:
        consider_entry_mod();
        break;
    case EntryResult::offer:
        entry_question(
            "expansion-update",
            oa::app::entry_question(oa::app::EntryQuestion::update, entry_ask, result.text),
            [this] { check_release(EntryAction::update); },
            [this] { check_release(EntryAction::cancel); }
        );
        break;
    case EntryResult::failed:
        entry_question(
            "expansion-retry",
            oa::app::entry_question(oa::app::EntryQuestion::retry, entry_ask, {}),
            [this] { check_release(EntryAction::check); }
        );
        break;
    case EntryResult::restarting:
        preferences[pending_entry] = "1";
        write_preferences();
        break;
    case EntryResult::download_failed:
        show(notice_of("Open Annihilation", result.text), "expansion-failure", {});
        break;
    default:
        break;
    }
}

void OaScreens::Parts::consider_entry_mod() {
    if (!entry_ask.mod_question.empty()) {
        entry_question(
            "expansion-mod",
            {{},
             entry_ask.mod_question,
             entry_ask.mod_switch_label,
             "switch-off",
             entry_ask.mod_cancel_label,
             "cancel"},
            [this] { switch_entry_mod(false); }
        );
        return;
    }
    start_offers();
    if (!offers.running()) {
        entry_step = Entry::ready;
        return;
    }
    entry_wait = 0;
    offered_package.reset();
    entry_step = Entry::catalogue;
    content::refresh_expansions(offers.session().service(), entry_ask.own_check);
    check_entry_package();
}

void OaScreens::Parts::package_failed(std::string reason) {
    entry_step = Entry::idle;
    std::cerr << "open-annihilation: entry: stopped: " << reason << '\n';
    if (!entry_ask.quiet)
        show(notice_of("Open Annihilation", std::move(reason)), "expansion-failure", {});
}

void OaScreens::Parts::check_entry_package() {
    namespace bundles = oa::data::content_bundles;
    auto& session = offers.session();
    const auto& user = *game_switch::current_request().files;
    const auto& bundle = *bundles::find_bundle(entry_ask.key);
    const auto current_package = [&] {
        return content::compare_expansion(user, bundle, *offered_package) ==
                   bundles::PackageCheck::current &&
               !content::war_room_version(user).empty();
    };
    if (entry_step == Entry::catalogue) {
        if (content::refreshing_expansions(session.service()) &&
            !content::entry_timed_out(entry_wait))
            return;
        offered_package = content::listed_expansion(session.service(), entry_ask);
        // The game supplies the console even when no catalogue has a package.
        if (!offered_package || current_package()) {
            entry_step = Entry::ready;
            return;
        }
        std::string why;
        const auto id = queue_download(
            offered_package->registry, entry_ask.key, content::DownloadReason::install, why
        );
        if (!id) {
            if (!entry_ask.quiet &&
                why == content::failure_text(content::DownloadFailure::install_id_off)) {
                auto look =
                    oa::app::entry_question(oa::app::EntryQuestion::services, entry_ask, {});
                const auto snapshot = session.service().snapshot();
                const auto target = content::download_target(
                    *snapshot, offered_package->registry, entry_ask.key, nullptr
                );
                look.paragraph = oa::app::services_sentence(
                    entry_ask,
                    oa::app::ServicesWording::install_id,
                    target && !target->registry_name.empty() ? target->registry_name
                                                             : offered_package->registry
                );
                entry_question("expansion-services", std::move(look), [this] {
                    oa::app::content::turn_install_id_on(preferences, offered_package->registry);
                    write_preferences();
                    offers.session().pass_install_ids(preferences);
                    entry_step = Entry::catalogue;
                });
                return;
            }
            package_failed(std::string(interface_text(why)));
            return;
        }
        entry_step = Entry::package;
        entry_download = *id;
        entry_percent = 0;
        entry_wait = 0;
    }
    auto& downloads = session.downloads();
    const auto progress = content::watch_expansion(downloads, entry_download);
    if (progress && progress->percent != entry_percent) {
        entry_wait = 0;
        entry_percent = progress->percent;
    }
    const bool finished = progress && (progress->installed || !progress->failure.empty());
    if (!finished && !content::entry_timed_out(entry_wait)) {
        if (!entry_ask.quiet)
            entry_work(
                Entry::package,
                "expansion-fetch",
                oa::app::fill_entry_token(
                    entry_ask.progress, "{percent}", std::to_string(entry_percent)
                ),
                entry_percent
            );
        return;
    }
    if (const auto* screen = layer->find("expansion-fetch"))
        layer->close(screen);
    if (progress && progress->installed && current_package()) {
        entry_step = Entry::ready;
        return;
    }
    if (!finished)
        downloads.cancel(entry_download);
    package_failed(
        progress && !progress->failure.empty()
            ? progress->failure
            : std::string(interface_text("The package could not be installed."))
    );
}

void OaScreens::Parts::switch_entry_mod(bool restore) {
    const auto& hooks = game_switch::switch_hooks();
    if (!hooks.restart || !hooks.request.profile)
        return;
    const std::string key(data::mods::folder_preference);
    if (restore) {
        preferences[key] = preferences.at(switched_folder);
        preferences.erase(switched_folder);
        preferences.erase(switched_name);
    } else {
        oa::app::EntryCarry carry;
        (void)oa::app::apply_mod_entry_answer(oa::app::ModAnswer::switch_off, carry);
        if (carry.pending)
            preferences[pending_entry] = "1";
        preferences[switched_folder] = entry_ask.mod_folder;
        preferences[switched_name] = entry_ask.mod_name;
        preferences.erase(key);
    }
    write_preferences();
    hooks.restart(hooks.context, runtime.folder);
    switching = true;
}

bool OaScreens::take_online_entry() {
    if (parts_->entry_step != Parts::Entry::ready)
        return false;
    parts_->entry_step = Parts::Entry::idle;
    parts_->visited = true;
    return true;
}

void OaScreens::Parts::advance_entry() {
    if (switching)
        return;
    switch (entry_step) {
    case Entry::files:
        check_files(EntryAction::poll);
        return;
    case Entry::feed:
    case Entry::download:
        check_release(EntryAction::poll);
        return;
    case Entry::catalogue:
    case Entry::package:
        check_entry_package();
        return;
    case Entry::repair:
        entry_step = Entry::idle;
        last_page = graphics::Page::game_content;
        (void)open_settings();
        return;
    case Entry::idle:
        break;
    default:
        return;
    }
    if ((entry_started && !visited) || runtime.in_war_room || runtime.match ||
        layer->modal_shown(false) || quiet_entry(runtime) ||
        !game_switch::current_request().profile)
        return;
    if (!entry_started && main_marks_shown()) {
        entry_started = true;
        read_preferences();
        oa::app::EntryCarry carry{preferences.contains(pending_entry)};
        if (oa::app::take_entry_request(carry)) {
            preferences.erase(pending_entry);
            write_preferences();
            if (open_game_list(runtime) && runtime.opponents) {
                auto& screens = *runtime.opponents;
                const auto items = screens.controls();
                for (std::size_t index = 0; index < items.size(); ++index)
                    if (same_name(items[index].name.text, "Boneyards")) {
                        if (screens.activate(index) == multiplayer::Action::online) {
                            screens.open("selectgame");
                            runtime.oa_screens->begin_online_entry();
                        }
                        break;
                    }
            }
            return;
        }
    } else if (!visited)
        return;
    visited = false;
    if (oa::app::decide_mod_leave(preferences.contains(switched_folder), leave_asked) !=
        oa::app::LeaveDecision::ask)
        return;
    leave_asked = true;
    const auto name = preferences.contains(switched_name) ? preferences.at(switched_name)
                                                          : preferences.at(switched_folder);
    kit::Question question;
    question.word = "expansion-leave";
    question.title = "Open Annihilation";
    question.lead =
        oa::app::fill_entry_token(interface_text("Switch {mod} back on?"), "{mod}", name);
    question.buttons = {
        {std::string(interface_text("Switch on")), true, "switch-on"},
        {std::string(interface_text("Not now")), false, "not-now"}
    };
    question.cancel_button = 1;
    show(std::move(question), "expansion-leave", [this](int32_t button) {
        const auto effect = oa::app::apply_mod_leave(
            button == 0 ? oa::app::LeaveAnswer::switch_on : oa::app::LeaveAnswer::not_now
        );
        if (effect.switch_on)
            switch_entry_mod(true);
        else if (effect.forget) {
            preferences.erase(switched_folder);
            preferences.erase(switched_name);
            write_preferences();
        }
    });
}

bool OaScreens::open_settings() {
    return parts_->open_settings();
}

void OaScreens::left_recording(const std::filesystem::path& watched, const WatchedPlace& place) {
    parts_->left_recording(watched, place);
}

bool OaScreens::open_recordings(const std::filesystem::path& watched, std::string problem) {
    return parts_->open_recordings(watched, std::move(problem));
}

bool OaScreens::update() {
    Parts& parts = *parts_;
    ++parts.library_host.tick;
    const bool library_shown = parts.layer->find(oa_layer::library_screen_name) != nullptr;
    // A download or a copy of a game moves on while its row shows, and a
    // download goes on once the Library has closed.
    if (library_shown ||
        std::ranges::any_of(
            parts.library_host.model.inputs.games.rows, &library::GameRow::installing
        )) {
        auto games = game_switch::current_games();
        games.only_section = parts.library_host.model.inputs.games.only_section;
        if (games != parts.library_host.model.inputs.games)
            parts.read_library();
    }
    if (parts.checks.active &&
        parts.checks.pump(parts.in_match(), parts.runtime.mutators_folder.parent_path()) &&
        library_shown)
        parts.read_library();
    if (library_shown)
        (void)parts.pump_recordings();
    if (library_shown || !parts.replay_source.empty())
        parts.take_recording();
    if (parts.library_host.model.inputs.replays.core_prime_offered &&
        (library_shown || parts.replay_feed.core_prime)) {
        parts.sharing.pump_core_share(parts.library_host);
        parts.replay_feed.pump(parts.replay_access());
    }
    parts.step_export();
    parts.pump_changes();
    parts.pump_files();
    parts.pump_offers();
    if (parts.entry_step != Parts::Entry::package)
        parts.show_challenge();
    if (const auto& files = game_switch::switch_hooks().game_content; files.follow_start != nullptr)
        files.follow_start(files.context, parts.runtime.folder, parts.update_scene());
    if (const auto& updates = game_switch::switch_hooks().updates;
        updates.tick != nullptr && updates.tick(updates.context, parts.update_scene()))
        parts.switching = true;
    parts.layer->tick();
    parts.offer_retry();
    parts.follow_requests();
    parts.advance_entry();
    parts.tell_missing_language();
    if (const bool shown = parts.overlay_shown(); shown != parts.overlay_noted) {
        parts.overlay_noted = shown;
        parts.runtime.pending.emplace_back(shown ? "Keys overlay open" : "Keys overlay closed");
    }
    Parts::Look now;
    now.place = parts.place();
    now.modal = modal();
    now.over_frame = over_frame();
    now.top = parts.layer->top();
    now.revision = now.top != nullptr ? now.top->revision() : 0;
    // The first look is what the menu that opened was drawn with.
    const bool changed = parts.look && now != *parts.look;
    parts.look = now;
    return changed;
}

bool OaScreens::wants_text() const {
    return parts_->wants_text;
}

bool OaScreens::switching() const {
    return parts_->switching;
}

void OaScreens::prompt(kit::Question asked, std::function<void(int32_t)> answer) {
    parts_->show(std::move(asked), "prompt", std::move(answer));
}

void OaScreens::switch_for_load(
    const std::filesystem::path& folder, const std::filesystem::path& save
) {
    const auto& hooks = game_switch::switch_hooks();
    try {
        auto values = prefs::load(*hooks.request.profile);
        values[std::string(data::mods::folder_preference)] = oa::platform::path_to_utf8(folder);
        prefs::save(*hooks.request.profile, values);
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: " << failure.what() << '\n';
        parts_->show_failure(
            library::switch_refused_note(interface_text("Settings were not saved."))
        );
        return;
    }
    *hooks.pending_load = save;
    hooks.restart(hooks.context, parts_->runtime.folder);
    parts_->switching = true;
}

void OaScreens::missing_mod_files(const oa::app::ModStartGaps& gaps) {
    auto& parts = *parts_;
    const auto& run = parts.runtime;
    auto notice = oa::app::mod_files_missing_notice(run.profile->name, gaps, run.mod_folder);
    oa_layer::NoticeScreen::Host host;
    host.open = [&parts] {
        const auto opening = parts.open_folder(parts.runtime.mod_folder);
        return opening.opened ? std::string{} : opening.reason;
    };
    auto& layer = *parts.layer;
    layer.push(
        std::make_unique<oa_layer::NoticeScreen>(
            layer, layer.view().game_screen, std::move(notice), std::move(host)
        )
    );
}

void OaScreens::ask_close() {
    auto& runtime = parts_->runtime;
    const bool network = runtime.in_room || (runtime.paused && runtime.paused->room);
    const bool campaign = runtime.story || (runtime.paused && runtime.paused->story);
    if (!network && runtime.showing_battle)
        (void)battle_without_cursor(runtime);
    kit::Question question;
    question.word = OaScreens::close_question;
    question.title = interface_text("Quit Open Annihilation?");
    if (runtime.watch)
        question.lead = interface_text("Playback will stop. The recording will be kept.");
    else if (network)
        question.lead =
            interface_text("You will leave the network battle and lose control of your army.");
    else if (campaign)
        question.lead = interface_text("You will lose unsaved progress in this mission.");
    else
        question.lead = interface_text("You will lose unsaved progress in this skirmish.");
    // Leave the keys on Cancel until the player chooses Quit.
    question.buttons = {
        {std::string(interface_text("Cancel")), false, "cancel"},
        {std::string(interface_text("Quit")), true, "quit"}
    };
    question.primary_button = 1;
    parts_->show(std::move(question), OaScreens::close_question, [&runtime](int32_t button) {
        if (button == 1) {
            runtime.cinema.quit = true;
        } else if (runtime.battle && !runtime.in_room && runtime.showing_battle) {
            // Do not play the time the question held the local battle.
            auto& state = *runtime.battle->state;
            state.game.last_clock = display_clock(state);
        }
    });
}

void OaScreens::notice(
    const char* id, const std::string& title, const std::string& body, bool offer_folder
) {
    Parts& parts = *parts_;
    static constexpr std::array<const char*, 2> button_ids{"ok", "open"};
    const std::string ok(interface_text("OK"));
    const std::string open(interface_text("Open folder"));
    const std::array<const char*, 2> buttons{ok.c_str(), open.c_str()};
    const char* const paragraph = body.c_str();
    oa::app::PromptRequest request;
    request.title = title.c_str();
    request.paragraphs = &paragraph;
    request.paragraph_count = 1;
    request.buttons = buttons.data();
    request.button_ids = button_ids.data();
    request.button_count = offer_folder ? 2 : 1;
    request.cancel_button = 0;
    request.primary_button = 0;
    request.user = &parts;
    request.answered = [](void* user, uint32_t, int32_t button) {
        if (button == 1)
            (void)Parts::of(user).open_folder(Parts::of(user).runtime.folder);
    };
    auto* screen = parts.layer->requested(parts.layer->queue_prompt(request));
    parts.boxes.push_back({screen, id});
}

void OaScreens::notice_now(const char* id, std::string title, std::string body) {
    parts_->show(notice_of(std::move(title), std::move(body)), id, {});
}

void OaScreens::show_iron_plague_notice() {
    Parts& parts = *parts_;
    const std::string title(interface_text("Iron Plague"));
    const std::string body(interface_text(
        "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
        "Iron Plague campaign and its maps are not available, and games that allow "
        "Creon cannot be joined."
    ));
    const char* const paragraph = body.c_str();
    const oa::app::NoticeRequest request{title.c_str(), &paragraph, 1};
    const auto* screen = parts.layer->requested(parts.layer->queue_notice(request));
    parts.boxes.push_back({screen, iron_plague_id});
    // It waits while another screen shows, and is reported once it stands.
    if (parts.layer->holds(screen))
        parts.report_notice(*screen);
    else
        parts.unreported = screen;
}

void OaScreens::Parts::report_notice(const oa_layer::LayerScreen& shown) {
    auto& report = runtime.pending;
    const auto placed = layer->placement_of(shown.name()).shown;
    std::ostringstream origin;
    origin << "Notice origin " << placed.x << ' ' << placed.y;
    report.push_back(origin.str());
    report.emplace_back(shown.interaction().focus_shown ? "Notice focus 1" : "Notice focus 0");
    report.push_back("OA screen " + std::string(iron_plague_id));
    const auto list = shown.display_list();
    for (const auto& control : list.controls) {
        if (!control.text.empty())
            report.push_back(control.text);
        if (!control.name.ends_with(".ok"))
            continue;
        std::ostringstream button;
        button << "Notice ok " << (placed.x + control.rect.x) << ' ' << (placed.y + control.rect.y)
               << ' ' << control.rect.width << ' ' << control.rect.height;
        report.push_back(button.str());
    }
}

bool OaScreens::notice_button_hovered() const {
    const auto* top = layer_->top();
    const char* id = parts_->box_id(top);
    return id != nullptr && std::string_view(id) == iron_plague_id &&
           top->interaction().hovered != kit::no_control;
}

// ---------------------------------------------------------------------------------------------
// The language notice and the welcome's language step

void OaScreens::Parts::tell_missing_language() {
    if (language_dismissed || !runtime.interface_language.empty() || !runtime.window || switching ||
        !main_marks_shown() || layer->modal_shown(false) || tour || !runtime.tour.hold ||
        *runtime.tour.hold == first_run::Hold::show)
        return;
    const auto catalogues = [this] {
        return offers.running() ? offers.session().service().snapshot() : nullptr;
    };
    const auto wanted =
        oa_layer::missing_language(preferences, current.language, catalogues().get());
    if (!wanted || !layer->screen_fonts() || oa_layer::language_notice_screen(layer.get()))
        return;
    oa_layer::LanguageNoticeHost host;
    host.catalogues = catalogues;
    host.queue = [this] {
        return offers.running() ? offers.session().downloads().view()
                                : std::vector<content::DownloadView>{};
    };
    host.draws = [this](std::string_view text) {
        const auto* fonts = layer->smooth_fonts();
        return !fonts || fonts->draws(text, oa::platform::text_font::Weight::bold);
    };
    host.download = [this](const content::OfferedLanguage& pack) {
        std::string why;
        return queue_download(pack.registry, pack.tag, content::DownloadReason::install, why)
            .has_value();
    };
    host.installed =
        [this, tag = wanted->tag, scanned = std::optional<uint64_t>{}](uint64_t item) mutable {
            if (scanned == item)
                return;
            scanned = item;
            offer_language_packs(runtime);
            if (!ui::language::destination_keeps(tag.c_str(), true))
                return;
            follow_interface_language(runtime);
            if (const auto& hooks = game_switch::switch_hooks(); hooks.show_language)
                hooks.show_language(hooks.context, tag);
            marks.relabel();
        };
    host.use_english = [this] { apply_language(runtime, "en"); };
    host.dismiss = [this] { language_dismissed = true; };
    oa_layer::show_language_notice(*layer, GamePlace::main_menu, *wanted, std::move(host));
    runtime.pending.push_back("OA screen " + runtime.oa_screens->screen_id());
}

/// Returns the registry a check adds to the language packs' own; empty for players.
std::string_view OaScreens::Parts::check_registry() const {
    return runtime.launch != nullptr && runtime.launch->check_first_run
               ? content::language_check_registry
               : std::string_view{};
}

/// Shows the languages this game can draw, those the registries offer among them.
bool OaScreens::Parts::fill_languages(first_run::Session& session) {
    std::shared_ptr<const content::Snapshot> catalogues;
    std::vector<content::OfferedLanguage> offered;
    std::vector<content::DownloadView> queue;
    if (offers.running()) {
        catalogues = offers.session().service().snapshot();
        offered = content::offered_languages(*catalogues);
        queue = offers.session().downloads().view();
    }
    const auto note = content::language_catalogue_note(
        catalogues.get(),
        content::language_downloads_on(catalogues.get(), tour_stored),
        check_registry()
    );
    content::LanguageCardFacts facts{
        .shown = oa::data::languages::interface_language().tag,
        .offered = offered,
        .queue = queue,
        .check_registry = check_registry(),
        .offline = first_run::packs_offline(note),
    };
    follow_wanted_language(facts);
    facts.failed_tag = refused_language;
    facts.failure = language_refusal;
    return content::show_language_cards(
        session, content::language_cards(facts), note, session.model.cards.empty()
    );
}

/// Shows the game in the language whose pack has arrived.
void OaScreens::Parts::follow_wanted_language(const content::LanguageCardFacts& facts) {
    if (wanted_language.empty())
        return;
    const auto* item = content::language_download(facts, wanted_language);
    if (item == nullptr || item->state != content::DownloadState::done)
        return;
    offer_language_packs(runtime);
    const auto* arrived = oa::data::languages::find_by_tag(wanted_language);
    if (arrived != nullptr && oa::data::languages::playable(*arrived)) {
        tour_answer.language = std::exchange(wanted_language, {});
        return;
    }
    refused_language = std::exchange(wanted_language, {});
    language_refusal =
        interface_text(content::failure_text(content::DownloadFailure::install_failed));
}

/// Downloads a language's pack, which the game then shows. A refusal is
/// kept on its card.
void OaScreens::Parts::get_language(const std::string& tag) {
    std::string why = "the catalogue has no such package";
    if (offers.running()) {
        const auto offered = content::offered_languages(*offers.session().service().snapshot());
        const auto pack = std::ranges::find(offered, tag, &content::OfferedLanguage::tag);
        if (pack != offered.end() &&
            queue_download(pack->registry, tag, content::DownloadReason::install, why)) {
            wanted_language = tag;
            return;
        }
    }
    refused_language = tag;
    language_refusal = interface_text(why);
}

/// Does what a control of the language step asks.
void OaScreens::Parts::ask_language(
    first_run::Session& session, const first_run::Outcome& outcome
) {
    const auto& cards = session.model.cards;
    switch (outcome.ask) {
    case first_run::Ask::pick: {
        if (outcome.index < 0 || static_cast<std::size_t>(outcome.index) >= cards.size())
            return;
        const auto& card = cards[static_cast<std::size_t>(outcome.index)];
        refused_language.clear();
        if (card.kind == first_run::CardKind::pack)
            get_language(card.tag);
        else
            tour_answer.language = card.tag;
        break;
    }
    case first_run::Ask::cancel_download:
        wanted_language.clear();
        if (offers.running())
            content::cancel_language_download(
                offers.session().downloads(), session, check_registry()
            );
        break;
    case first_run::Ask::retry_download: {
        const auto* card = content::centred_language(session);
        if (card == nullptr)
            return;
        refused_language.clear();
        if (offers.running() && content::retry_language_download(
                                    offers.session().downloads(), session, check_registry()
                                ))
            wanted_language = card->tag;
        else
            get_language(card->tag);
        break;
    }
    default:
        break;
    }
}

void OaScreens::open_tour(const prefs::Values& stored) {
    Parts& parts = *parts_;
    Runtime& runtime = parts.runtime;
    const auto asked = game_switch::switch_hooks().language_asked;
    first_run::Model opening;
    // After a setup on this start its last two steps show here, counted and
    // titled as the setup's others were.
    const auto continues = game_switch::switch_hooks().setup_continues;
    const bool goes_on = continues != nullptr && continues();
    if (goes_on) {
        opening.walk = first_run::Walk::located;
        opening.leave = first_run::Leave::quit;
        const auto by_keys = game_switch::switch_hooks().setup_by_keys;
        opening.opened_by_key = by_keys != nullptr && by_keys();
    }
    opening.step = goes_on || (asked != nullptr && asked()) ? first_run::Step::online
                                                            : first_run::Step::language;
    opening.online_on = content::online_features_on(stored);
    parts.tour_stored = stored;
    // The packs come from the registries, which are asked as Total
    // Annihilation's start asks them.
    parts.start_offers();
    if (content::read_check_for_updates(stored) == content::CheckForUpdates::automatically)
        parts.refresh_offers();
    opening.sample_game = library::GameSlot::kingdoms;
    oa_layer::FirstRunScreen::Host host;
    host.now = [&runtime] { return uint64_t{runtime.now}; };
    host.pulse_frame_ms = tour_pulse_ms;
    host.choose_online = [&parts](bool on) { parts.tour_answer.online = on; };
    host.finish = [&parts] { parts.tour_answer.finished = true; };
    host.fill = [&parts](first_run::Session& session) { return parts.fill_languages(session); };
    host.leave_step = [&parts](first_run::Session& session) {
        if (const auto* card = content::language_to_store(session, parts.tour_stored))
            parts.tour_answer.language = card->tag;
        return true;
    };
    host.ask = [&parts](first_run::Session& session, const first_run::Outcome& outcome) {
        parts.ask_language(session, outcome);
    };
    // The menu's buttons show in the spotlight with none of them chosen.
    marks.leave();
    parts.mark_focus();
    auto screen = std::make_unique<oa_layer::FirstRunScreen>(
        *parts.layer, std::move(opening), std::move(host)
    );
    parts.tour = screen.get();
    parts.boxes.push_back({screen.get(), tour_id});
    parts.layer->push(std::move(screen));
}

void OaScreens::follow_online(const prefs::Values& stored) {
    Parts& parts = *parts_;
    parts.tour_stored = stored;
    if (!parts.offers.running())
        return;
    auto& session = parts.offers.session();
    session.pass_install_ids(stored);
    session.service().set_check_for_updates(content::read_check_for_updates(stored));
}

std::optional<oa::ui::first_run::Step> OaScreens::tour_step() const {
    return parts_->tour != nullptr ? std::optional(parts_->tour->step()) : std::nullopt;
}

bool OaScreens::setup_goes_on() const {
    return parts_->tour != nullptr && parts_->tour->walk() == first_run::Walk::located;
}

TourAnswer OaScreens::take_tour_answer() {
    return std::exchange(parts_->tour_answer, {});
}

void OaScreens::read_settings() {
    parts_->read_settings();
}

void OaScreens::keyboard_changed() {
    parts_->reload_keys();
}

oa::platform::screen_reader::Preference OaScreens::reader() const {
    return reader_preference(parts_->current);
}

settings::MenuDisplay OaScreens::display() const {
    return settings::display_choices(parts_->current);
}

uint32_t OaScreens::frame_wait_ms() const {
    return 1000 / display().frame_rate;
}

bool OaScreens::escape_opens_menu() const {
    const bool stored = game_switch::switch_hooks().settings != nullptr ||
                        game_switch::current_request().profile != nullptr;
    return (stored || parts_->kept) && parts_->current.escape_opens_menu;
}

void OaScreens::draw(Frame& frame) {
    auto& layer = *layer_;
    const bool in_match = parts_->in_match();
    // The window draws and darkens a battle's layer over the frame.
    if (in_match && parts_->runtime.window)
        return;
    const auto before = picture_of(frame);
    auto drawn = before;
    if (in_match) {
        layer.compose_match(drawn);
    } else {
        if (parts_->main_marks_shown())
            layer.front_buttons().draw(&drawn);
        layer.darken_front_end(drawn);
        if (!parts_->runtime.window)
            layer.compose_front_end(drawn);
    }
    take_picture(before, drawn, frame);
}

} // namespace oa::kingdoms::app
