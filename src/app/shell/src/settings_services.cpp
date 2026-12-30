// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The servers of the Settings members of EngineServices, for whichever game
// is running (settings_services.hpp).
#include "oa/app/shell/settings_services.hpp"

#include "oa/app/shell/settings_sink.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/platform/screen_reader/speech.hpp"
#include "oa/ui/engine_settings/file_types.hpp"

#include <cstddef>
#include <iostream>
#include <tuple>
#include <utility>

namespace oa::app {

namespace {

namespace settings = oa::ui::engine_settings;
namespace bridge = oa::platform::screen_reader;
namespace file_types = oa::platform::file_types;

/// Tells the screen reader the preference the preferences now hold. A
/// change forgets the last spoken focus. The bridge attaches on the next
/// frame.
///
/// @param values the preferences
void note_screen_reader_preference(const oa::platform::preferences::Values& values) {
    const auto found = values.find(std::string{bridge::preference_key});
    const std::string_view stored =
        found == values.end() ? std::string_view{} : std::string_view{found->second};
    bridge::set_preference(bridge::preference_of(stored));
}

/// The two keys colour vision reads, as the preferences hold them now.
///
/// @param values the preferences
/// @return the mode's text and the shape cues' text, each empty when absent
std::pair<std::string, std::string>
colour_vision_keys(const oa::platform::preferences::Values& values) {
    const auto text_of = [&values](std::string_view key) {
        const auto found = values.find(std::string{key});
        return found == values.end() ? std::string{} : found->second;
    };
    return {text_of(settings::key::colour_vision), text_of(settings::key::shape_cues)};
}

/// Writes what a file-type change did.
///
/// @param result what the change did
void log_file_type_change(const file_types::Registration& result) {
    for (const auto& line : result.lines)
        std::cerr << "open-annihilation: file types: " << line << '\n';
    if (!result.error.empty())
        std::cerr << "open-annihilation: file types: " << result.error << '\n';
}

/// The sentence for types OK asked off that this copy still opens. Empty when
/// none stayed.
///
/// @param asked what OK asked
/// @param open what the system reports now
/// @return the hint; empty when nothing stayed
std::string kept_opener_hint_for(const file_types::TypeSet asked, const file_types::TypeSet open) {
    const std::vector<std::string> stayed = file_types::extensions_still_opened(asked, open);
    std::vector<std::string_view> dotted;
    dotted.reserve(stayed.size());
    for (const std::string& extension : stayed)
        dotted.emplace_back(extension);
    return settings::kept_opener_hint(dotted);
}

/// Sets the six switches from what the system reports, where a switch is the
/// default opener. A question that fails leaves that switch as the dialog
/// already shows it and is logged. The hint under File Type Registration
/// names a type this copy still opens that OK asked off, and clears when the
/// read-back matches what was asked.
///
/// @param dialog the dialog just opened
/// @return what the system reported; nullopt where a switch is not the opener
std::optional<file_types::OpenerReport> show_system_openers(settings::Dialog& dialog) {
    if (!file_types::default_opener_is_a_setting() || !dialog.file_type_switches)
        return std::nullopt;
    const file_types::Handler application = file_types::running_application();
    if (application.bundle_id.empty())
        return std::nullopt;
    const file_types::OpenerReport report = file_types::reported_openers(
        file_types::system_handler_calls(),
        application.bundle_id,
        settings::file_type_set(dialog.chosen)
    );
    if (!report.error.empty())
        std::cerr << "open-annihilation: file types: " << report.error << '\n';
    settings::set_file_type_switches(dialog.opened, report.open);
    settings::set_file_type_switches(dialog.chosen, report.open);
    return report;
}

/// Sets Open replay files from whether this copy opens .oademo, where a
/// switch is the default opener. A question that fails leaves the switch as
/// the preferences had it. .tad has no default-opener switch.
///
/// @param dialog the dialog just opened
void show_replay_opener(settings::Dialog& dialog) {
    if (!file_types::default_opener_is_a_setting() || !dialog.file_type_switches)
        return;
    const file_types::Handler application = file_types::running_application();
    if (application.bundle_id.empty())
        return;
    const file_types::ReplayOpenerReport report = file_types::reported_replay_opener(
        file_types::system_handler_calls(), application.bundle_id, dialog.chosen.replays_open_files
    );
    if (!report.error.empty()) {
        std::cerr << "open-annihilation: file types: " << report.error << '\n';
        return;
    }
    dialog.opened.replays_open_files = report.open;
    dialog.chosen.replays_open_files = report.open;
}

/// Registers or withdraws replay files, or, where a switch is the default
/// opener, asks whether this copy opens .oademo. The eight types are not
/// touched.
///
/// @param open this copy should open replay files
void apply_replay_file_choice(bool open) {
    if (file_types::default_opener_is_a_setting()) {
        log_file_type_change(
            file_types::apply_replay_opener(
                file_types::system_handler_calls(), file_types::running_application(), open
            )
        );
        return;
    }
    const auto executable = file_types::running_executable();
    if (!executable)
        return;
    if (open)
        log_file_type_change(file_types::register_replay_files(*executable, window_icon_png(), {}));
    else
        log_file_type_change(file_types::withdraw_replay_files());
}

/// Registers the file types `chosen` leaves on and withdraws the rest, where
/// this system takes a registration at run time. Where a switch is the
/// default opener, asks the system to change only the switches that moved.
/// A registration that skips or fails withdraws nothing.
///
/// @param opened the settings the dialog opened with
/// @param chosen the settings OK is keeping
/// @return true when the system was asked and this copy is an application
bool apply_chosen_file_types(
    const settings::EngineSettings& opened, const settings::EngineSettings& chosen
) {
    if (file_types::default_opener_is_a_setting()) {
        const std::vector<file_types::OpenerChange> changes =
            settings::moved_file_type_switches(opened, chosen);
        if (changes.empty())
            return false;
        const file_types::Registration done = file_types::apply_opener_changes(
            file_types::system_handler_calls(), file_types::running_application(), changes
        );
        log_file_type_change(done);
        // A run that is not an application never asked the system, so it
        // does not claim the opener stayed.
        bool skipped = !done.supported;
        for (const std::string& line : done.lines)
            skipped = skipped || line.rfind("skipped:", 0) == 0;
        return !skipped;
    }
    const auto executable = file_types::running_executable();
    if (!executable)
        return false;
    const file_types::TypeSet enabled = settings::file_type_set(chosen);
    const auto done = file_types::register_file_types(*executable, window_icon_png(), {}, enabled);
    log_file_type_change(done);
    if (!done.supported || !done.error.empty())
        return false;
    for (const auto& line : done.lines)
        if (line.rfind("skipped:", 0) == 0)
            return false;
    log_file_type_change(file_types::withdraw_file_types(enabled.complement()));
    return false;
}

} // namespace

SettingsServices::SettingsServices(const SettingsHost& host) : host_(host) {
}

SettingsServices::~SettingsServices() {
    // A retry the player never confirmed is put back before the run ends,
    // so that its clean exit writes the records the dialog opened with.
    if (records_host_ != nullptr)
        records_host_->restore_records();
}

settings::EngineSettings& SettingsServices::current() const {
    return *host_.settings(host_.context);
}

oa::platform::preferences::Values* SettingsServices::preferences() const {
    return host_.preferences != nullptr ? host_.preferences(host_.context) : nullptr;
}

// -------------------------------------------------------------------------------------------
// The settings in effect

const settings::EngineSettings& SettingsServices::in_effect() {
    const settings::EngineSettings& now = current();
    if (host_.left_click_orders == nullptr)
        return now;
    const bool left_click = host_.left_click_orders(host_.context);
    if (now.left_click_orders == left_click)
        return now;
    shown_ = now;
    shown_.left_click_orders = left_click;
    return shown_;
}

const settings::EngineSettings& SettingsServices::taken_live() {
    settings::EngineSettings& now = current();
    if (host_.take_live != nullptr)
        host_.take_live(host_.context, now);
    if (host_.frame_stats_shown != nullptr)
        now.frame_stats = host_.frame_stats_shown(host_.context);
    // Other parts of the program write the recording keys into the
    // preferences, so the dialog shows what they hold.
    if (const auto* values = preferences()) {
        settings::read_replays_settings(*values, now);
        const settings::Inputs inputs =
            host_.inputs != nullptr ? host_.inputs(host_.context) : settings::Inputs{};
        settings::restore_own_replay_keep(*values, now, inputs.own_keys);
    }
    return now;
}

void SettingsServices::apply(const settings::EngineSettings& chosen, SettingsStep step) {
    settings::EngineSettings& now = current();
    const settings::EngineSettings before = now;
    // The settings in effect first: what serves the rows reads them there.
    now = chosen;
    if (host_.engine == nullptr)
        return;
    const GameSurface game = host_.game != nullptr ? host_.game(host_.context) : GameSurface{};
    apply_settings(host_.engine(host_.context), game, before, chosen, step);
}

settings::EngineSettings SettingsServices::defaults() const {
    if (host_.defaults != nullptr)
        if (const auto* own = host_.defaults(host_.context))
            return *own;
    return settings::default_settings(
        host_.inputs != nullptr ? host_.inputs(host_.context) : settings::Inputs{}
    );
}

std::optional<std::string> SettingsServices::save(
    const settings::EngineSettings& opened, const settings::EngineSettings& chosen, bool restored
) {
    auto* values = preferences();
    if (values == nullptr)
        return std::nullopt;
    settings::EngineSettings stored = opened;
    if (host_.amend_stored != nullptr)
        host_.amend_stored(host_.context, stored);
    // Read as the renderer that draws in its place, a retired word goes with
    // this save, whichever setting changed.
    std::ignore = settings::move_retired_renderer(*values);
    // What the command line set lasts for this run, including when Restore
    // defaults writes the other settings back.
    std::vector<std::pair<std::string, std::optional<std::string>>> held;
    if (host_.run_held_keys != nullptr)
        for (std::string& key : host_.run_held_keys(host_.context)) {
            const auto found = values->find(key);
            held.emplace_back(
                std::move(key),
                found != values->end() ? std::optional<std::string>{found->second} : std::nullopt
            );
        }
    const settings::Inputs inputs =
        host_.inputs != nullptr ? host_.inputs(host_.context) : settings::Inputs{};
    settings::write_settings(
        *values, stored, chosen, defaults(), restored, inputs.profile_id, inputs.own_keys
    );
    for (const auto& [key, value] : held) {
        if (value)
            (*values)[key] = *value;
        else
            values->erase(key);
    }
    if (host_.write_game_keys != nullptr)
        host_.write_game_keys(host_.context, opened, chosen, restored);
    return host_.write_preferences != nullptr ? host_.write_preferences(host_.context)
                                              : std::nullopt;
}

// -------------------------------------------------------------------------------------------
// The open dialog's session

void SettingsServices::opening(SettingsOpening& opening) {
    retries_taken_ = 0;
    records_host_ = nullptr;
    void* const context = host_.context;
    opening.defaults = defaults();
    if (host_.lock_state != nullptr)
        opening.state = host_.lock_state(context);
    if (host_.version != nullptr)
        opening.version = host_.version(context);
    if (host_.acceleration != nullptr)
        opening.acceleration = host_.acceleration(context);
    if (host_.system_language != nullptr)
        opening.system_language = host_.system_language(context);
    opening.touch = host_.touch != nullptr && host_.touch(context);
    opening.controller = host_.controller != nullptr && host_.controller(context);
    opening.game_files = host_.game_files_offered != nullptr && host_.game_files_offered(context);
    opening.page = host_.last_page != nullptr ? *host_.last_page(context) : last_page_;
    opening.developer =
        host_.last_developer != nullptr ? *host_.last_developer(context) : last_developer_;
}

void SettingsServices::fill(settings::Dialog& dialog) {
    // Nothing can speak when this build leaves the bridge out and the
    // system has no voice. The status line is that fact, and only then.
    dialog.speech_unavailable = !bridge::compiled_in() && !bridge::voice_available();
    if (const auto* values = preferences())
        dialog.access_at_open = settings::capture_access_preferences(*values);
    // Screen size offers Desktop and the display's own sizes. In a window it
    // opens at the window's own size, shown as Custom where the display
    // offers no such size; in full screen, and without a window, at the
    // setting, listed where the display does not offer it.
    if (host_.screen_sizes != nullptr) {
        std::vector<settings::ScreenSize> offered;
        std::optional<settings::ScreenSize> window;
        host_.screen_sizes(host_.context, offered, window);
        settings::set_screen_sizes(dialog, offered, window);
        window_screen_size_shown_ = window.has_value();
    } else {
        window_screen_size_shown_ = dialog.window_screen_size.has_value();
    }
    if (host_.fill_rows != nullptr)
        host_.fill_rows(host_.context, dialog);
}

void SettingsServices::finish_filling(settings::Dialog& dialog) {
    // Where a switch is the default opener, the six switches show what the
    // system reports now, not the stored preference. A start does not
    // change an opener; only a switch that moves, at OK, does.
    if (const std::optional<file_types::OpenerReport> report = show_system_openers(dialog)) {
        if (file_type_asked_ && report->error.empty())
            file_type_kept_hint_ = kept_opener_hint_for(*file_type_asked_, report->open);
        dialog.file_type_kept_hint = file_type_kept_hint_;
    }
    show_replay_opener(dialog);
    if (host_.fill_key_layout != nullptr)
        host_.fill_key_layout(host_.context, dialog);
}

bool SettingsServices::refresh(settings::Dialog& dialog) {
    void* const context = host_.context;
    bool changed = false;
    if (host_.acceleration != nullptr)
        changed = settings::set_acceleration_status(dialog, host_.acceleration(context)) ==
                  settings::DialogAction::redraw;
    // The machine's graphics cards for the Graphics card row: one card
    // locks the row with its name. The row also says when the window is
    // drawn on a card other than the one the setting asked the drivers for.
    if (host_.graphics_cards != nullptr)
        changed = settings::set_graphics_cards(dialog, host_.graphics_cards(context)) ==
                      settings::DialogAction::redraw ||
                  changed;
    const bool controller = host_.controller != nullptr && host_.controller(context);
    changed =
        settings::set_touch_controls(dialog, host_.touch != nullptr && host_.touch(context)) ==
            settings::DialogAction::redraw ||
        changed;
    changed = settings::set_controller_section(
                  dialog, controller, host_.steam_input != nullptr && host_.steam_input(context)
              ) == settings::DialogAction::redraw ||
              changed;
    if (host_.refresh_rows != nullptr)
        changed = host_.refresh_rows(context, dialog) || changed;
    return changed;
}

void SettingsServices::end_work() {
    if (host_.end_work != nullptr)
        host_.end_work(host_.context);
}

void SettingsServices::take_renderer_retry(const settings::Dialog& dialog) {
    if (dialog.forget_renderer_failures == retries_taken_)
        return;
    retries_taken_ = dialog.forget_renderer_failures;
    RendererHost* const renderer =
        host_.renderer_host != nullptr ? host_.renderer_host(host_.context) : nullptr;
    if (renderer != nullptr) {
        // The host keeps what the dialog opened with for Cancel, not what an
        // earlier retry in it left.
        records_host_ = renderer;
        std::ignore = records_host_->clear_records();
    }
    if (host_.forget_render_failures != nullptr)
        host_.forget_render_failures(host_.context);
}

void SettingsServices::keep_renderer_records() {
    if (records_host_ != nullptr)
        records_host_->keep_cleared_records();
    records_host_ = nullptr;
}

void SettingsServices::restore_renderer_records() {
    if (records_host_ != nullptr)
        records_host_->restore_records();
    records_host_ = nullptr;
}

void SettingsServices::apply_changed(settings::Dialog& dialog) {
    // A Screen size moved to applies when OK is pressed; until then it
    // stays as it was. The checks for updates do too, and so does which
    // file types the game opens. An Interface size applies as it is chosen.
    // Cancel puts back what the dialog opened with.
    settings::EngineSettings live = dialog.chosen;
    live.screen_size = dialog.opened.screen_size;
    live.content_check = dialog.opened.content_check;
    live.update_check = dialog.opened.update_check;
    live.update_download = dialog.opened.update_download;
    live.update_install = dialog.opened.update_install;
    apply(live, SettingsStep::changed);
    if (host_.apply_key_layout != nullptr)
        host_.apply_key_layout(host_.context, dialog);
    if (host_.follow_change != nullptr)
        host_.follow_change(host_.context, dialog);
}

void SettingsServices::follow_access_preferences(const oa::platform::preferences::Values& values) {
    if (host_.apply_colour_vision != nullptr)
        host_.apply_colour_vision(host_.context);
    note_screen_reader_preference(values);
}

void SettingsServices::apply_access_choices(const settings::EngineSettings& chosen) {
    auto* values = preferences();
    if (values == nullptr || host_.apply_colour_vision == nullptr)
        return;
    // Colour vision and the screen reader follow the row at once. The keys
    // are what those readers look at between frames. Only a change of the
    // colour keys draws the team colours again, so another row, a slider
    // dragged in a match among them, does not.
    const auto colours_before = colour_vision_keys(*values);
    settings::store_access_preferences(*values, chosen);
    if (colour_vision_keys(*values) != colours_before)
        host_.apply_colour_vision(host_.context);
    note_screen_reader_preference(*values);
}

KeptSettings SettingsServices::keep(settings::Dialog& dialog) {
    void* const context = host_.context;
    KeptSettings kept;
    keep_renderer_records();
    // A Screen size moved to is stored (as the host stores it) and applied
    // at once, also where it is the setting already, as a window sized by
    // hand snaps back to it.
    settings::EngineSettings chosen = dialog.chosen;
    const bool screen_size_moved = chosen.screen_size != dialog.opened.screen_size ||
                                   (window_screen_size_shown_ && !dialog.window_screen_size);
    if (screen_size_moved && host_.stored_screen_size != nullptr)
        chosen.screen_size = host_.stored_screen_size(context, chosen.screen_size);
    const bool file_types_changed =
        !settings::moved_file_type_switches(dialog.opened, chosen).empty();
    const bool replay_files_changed = chosen.replays_open_files != dialog.opened.replays_open_files;
    // What the same save writes is stored before the settings.
    if (host_.keep_rows != nullptr)
        host_.keep_rows(context, dialog, chosen, KeepMoment::before_apply);
    // The game's own rows are stored with this step.
    apply(chosen, SettingsStep::kept);
    // The registration follows the settings OK kept, at once. Cancel never
    // reaches here, and a switch moved before OK does not either.
    const bool openers = host_.openers_follow_ok != nullptr && host_.openers_follow_ok(context);
    if (replay_files_changed && openers)
        apply_replay_file_choice(chosen.replays_open_files);
    if (file_types_changed && openers && apply_chosen_file_types(dialog.opened, chosen)) {
        const file_types::TypeSet asked = settings::file_type_set(chosen);
        file_type_asked_ = asked;
        const file_types::Handler application = file_types::running_application();
        const file_types::OpenerReport report = file_types::reported_openers(
            file_types::system_handler_calls(), application.bundle_id, asked
        );
        if (report.error.empty())
            file_type_kept_hint_ = kept_opener_hint_for(asked, report.open);
    }
    auto* values = preferences();
    // Changed registered keys join the values the save keeps, and their
    // owners are told once the save succeeds.
    kept.registered = settings::registered_writes(dialog);
    if (values != nullptr)
        for (const settings::RegisteredWrite& write : kept.registered)
            (*values)[write.key] = write.value;
    if (host_.keep_rows != nullptr)
        host_.keep_rows(context, dialog, chosen, KeepMoment::before_save);
    // A row changed while the dialog was open wrote the access keys for
    // the live colours and the reader. OK writes against the file as it
    // was when the dialog opened, then those readers follow what was kept.
    if (values != nullptr)
        settings::restore_access_preferences(*values, dialog.access_at_open);
    kept.failure = save(dialog.opened, chosen, dialog.restored);
    if (values != nullptr)
        follow_access_preferences(*values);
    if (host_.keep_rows != nullptr)
        host_.keep_rows(context, dialog, chosen, KeepMoment::after_save);
    if (screen_size_moved)
        kept.screen_size = chosen.screen_size;
    return kept;
}

void SettingsServices::note_left(settings::Page page, const settings::DeveloperList& developer) {
    void* const context = host_.context;
    (host_.last_page != nullptr ? *host_.last_page(context) : last_page_) = page;
    (host_.last_developer != nullptr ? *host_.last_developer(context) : last_developer_) =
        developer;
}

void SettingsServices::apply_screen_size(settings::ScreenSize size) {
    if (host_.apply_screen_size != nullptr)
        host_.apply_screen_size(host_.context, size);
}

void SettingsServices::report_failed_save(const std::string& reason) {
    std::cerr << "open-annihilation: settings were not saved: " << reason << '\n';
    // The engine's own words, in the player's language when the interface
    // catalogue has them.
    if (host_.tell_player != nullptr)
        host_.tell_player(
            host_.context, oa::data::languages::interface_text(settings_not_saved_text)
        );
}

void SettingsServices::put_back(settings::Dialog& dialog) {
    restore_renderer_records();
    // Cancel put the opened choice back. The host writes that, and loads
    // it, when the choice had already been stored.
    if (host_.apply_key_layout != nullptr)
        host_.apply_key_layout(host_.context, dialog);
    apply(dialog.opened, SettingsStep::changed);
    // Cancel puts the access keys back as the file held them, and the
    // colours and the reader follow that.
    if (auto* values = preferences()) {
        settings::restore_access_preferences(*values, dialog.access_at_open);
        follow_access_preferences(*values);
    }
}

void SettingsServices::take_request(settings::Dialog& dialog, settings::DialogAction action) {
    if (host_.take_request != nullptr)
        host_.take_request(host_.context, dialog, action);
}

FolderOpening SettingsServices::open_folder(const std::filesystem::path& folder) {
    return host_.open_folder != nullptr ? host_.open_folder(host_.context, folder)
                                        : FolderOpening{};
}

// -------------------------------------------------------------------------------------------
// The shared rows the program draws or stores

bool SettingsServices::max_frame_rate_given() const {
    return host_.max_frame_rate_given != nullptr && host_.max_frame_rate_given(host_.context);
}

void SettingsServices::set_max_frame_rate(uint32_t frames_per_second) {
    if (host_.max_frame_rate == nullptr)
        return;
    if (uint32_t* const rate = host_.max_frame_rate(host_.context))
        *rate = frames_per_second;
}

void SettingsServices::apply_render_tier(
    settings::Renderer renderer, settings::HardwareAcceleration acceleration
) {
    if (host_.apply_render_tier != nullptr)
        host_.apply_render_tier(host_.context, renderer, acceleration);
}

void SettingsServices::apply_output_mode(
    settings::MenuScaling menu, bool hud_scaled, bool menu_moved, bool hud_moved
) {
    if (host_.apply_output_mode != nullptr)
        host_.apply_output_mode(host_.context, menu, hud_scaled, menu_moved, hud_moved);
}

void SettingsServices::show_frame_stats(bool shown) {
    if (host_.show_frame_stats != nullptr)
        host_.show_frame_stats(host_.context, shown);
}

void SettingsServices::note_graphics_card_change(settings::GraphicsCard card) {
    if (host_.write_graphics_card == nullptr)
        return;
    // The system's own record is the player's: a run on a preferences file
    // of its own leaves it as it is.
    const settings::Inputs inputs =
        host_.inputs != nullptr ? host_.inputs(host_.context) : settings::Inputs{};
    if (inputs.players_own_profile)
        host_.write_graphics_card(host_.context, card);
}

void SettingsServices::apply_game_files_backups(bool backed_up) {
    if (host_.apply_game_files_backups != nullptr)
        host_.apply_game_files_backups(host_.context, backed_up);
}

} // namespace oa::app
