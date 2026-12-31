// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Open Annihilation's screens in a build without the platform layer, which
// has no OA layer: the menus keep their buttons' places and keys, and no
// screen opens over them.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

struct OaScreens::Parts {
    Runtime& runtime;   ///< the run
    bool enter = false; ///< one quiet visit requested by the connection panel
};

OaScreens::OaScreens(Runtime& runtime) : parts_(std::make_unique<Parts>(Parts{runtime})) {
}

OaScreens::~OaScreens() = default;

void OaScreens::open_menu(const char* menu, oa::ui::kit::Point shift) {
    marks.open(menu, shift);
}

void OaScreens::offer_room_packages(LanRoom&) {
}

std::string OaScreens::other_pack_release(const LanRoom&) const {
    return {};
}

void OaScreens::bind_window() {
}

void OaScreens::release_pictures() {
}

bool OaScreens::modal() const {
    return false;
}

bool OaScreens::over_frame() const {
    return false;
}

bool OaScreens::cursor_over_layer() const {
    return false;
}

bool OaScreens::overlay_shown() const {
    return false;
}

std::string OaScreens::screen_id() const {
    return marks.name();
}

void OaScreens::list_controls(std::vector<oa::app::AutomationControl>&) const {
}

std::string OaScreens::screen_line() const {
    return marks.name();
}

std::optional<bool> OaScreens::take_first(const MenuEvent&) {
    return std::nullopt;
}

bool OaScreens::take_pad_action(oa::ui::pad_controls::Action) {
    return false;
}

bool OaScreens::take_pad_stick(float) {
    return false;
}

bool OaScreens::hover(const MenuEvent& event) {
    return marks.point(event.x, event.y);
}

bool OaScreens::take(const MenuEvent& event) {
    const auto key = kit_key_of(event, event.shift);
    return key && marks.key(*key).taken;
}

void OaScreens::ask_close() {
    parts_->runtime.cinema.quit = true;
}

void OaScreens::begin_online_entry() {
    parts_->enter = true;
}

bool OaScreens::take_online_entry() {
    const bool enter = parts_->enter;
    parts_->enter = false;
    return enter;
}

bool OaScreens::open_settings() {
    return false;
}

void OaScreens::open_map_browser() {
}

bool OaScreens::open_recordings(const std::filesystem::path&, std::string) {
    return false;
}

void OaScreens::tell_recorded_battle(const std::filesystem::path&) {
}

bool OaScreens::update() {
    return false;
}

void OaScreens::aim_recording_camera() {
}

bool OaScreens::wants_text() const {
    return false;
}

bool OaScreens::switching() const {
    return false;
}

void OaScreens::prompt(oa::ui::kit::Question asked, std::function<void(int32_t)>) {
    notice("prompt", asked.title, asked.lead);
}

void OaScreens::switch_for_load(const std::filesystem::path&, const std::filesystem::path&) {
}

void OaScreens::missing_mod_files(const oa::app::ModStartGaps& gaps) {
    const auto& run = parts_->runtime;
    const auto told = oa::app::mod_files_missing_notice(run.profile->name, gaps, run.mod_folder);
    notice("content-notice", told.title, told.paragraphs.front().text);
}

void OaScreens::notice(const char*, const std::string& title, const std::string& body, bool) {
    // No screen shows it, so the run's report does.
    parts_->runtime.pending.push_back(title + ": " + body);
}

void OaScreens::notice_now(const char* id, std::string title, std::string body) {
    notice(id, title, body);
}

void OaScreens::show_iron_plague_notice() {
}

bool OaScreens::notice_button_hovered() const {
    return false;
}

void OaScreens::open_tour(const oa::platform::preferences::Values& /*stored*/) {
}

void OaScreens::follow_online(const oa::platform::preferences::Values& /*stored*/) {
}

bool OaScreens::setup_goes_on() const {
    return false;
}

std::optional<oa::ui::first_run::Step> OaScreens::tour_step() const {
    return std::nullopt;
}

TourAnswer OaScreens::take_tour_answer() {
    return {};
}

void OaScreens::read_settings() {
}

void OaScreens::keyboard_changed() {
}

oa::platform::screen_reader::Preference OaScreens::reader() const {
    return {};
}

oa::ui::settings::MenuDisplay OaScreens::display() const {
    return oa::ui::settings::display_choices(
        oa::ui::settings::active_settings(
            parts_->runtime.services, {.units_per_player = unit_limits}
        )
    );
}

uint32_t OaScreens::frame_wait_ms() const {
    return 1000 / display().frame_rate;
}

bool OaScreens::escape_opens_menu() const {
    return oa::ui::settings::active_settings(
               parts_->runtime.services, {.units_per_player = unit_limits}
    )
        .escape_opens_menu;
}

bool OaScreens::comma_opens_settings() const {
    return true;
}

void OaScreens::draw(present::surface::Frame&) {
}

} // namespace oa::kingdoms::app
