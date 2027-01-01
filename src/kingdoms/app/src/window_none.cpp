// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window in a build without the platform layer, which opens no
// window: opening one ends the start with that reason.

#include "window.hpp"

#include "player_screen.hpp"

#include "oa/ui/key_bindings/input.hpp"

#include <stdexcept>

namespace oa::kingdoms::app {

struct Window::Parts {};

oa::ui::key_bindings::KeyboardMap player_keyboard() {
    return oa::ui::key_bindings::KeyboardMap::us();
}

std::unique_ptr<PlayerScreen> open_player_screen(std::string& error) {
    error = "This build draws on no graphics device.";
    return nullptr;
}

Window::Window() : parts_(std::make_unique<Parts>()) {
}

Window::~Window() = default;

void Window::open(
    const char*, int32_t, int32_t, const oa::ui::settings::MenuDisplay&, const WindowSettings&
) {
    throw std::runtime_error("This build opens no window. Pass --headless-check.");
}

void Window::tell_pointer() noexcept {
}

void Window::configure(const oa::ui::settings::MenuDisplay&) {
}

std::vector<oa::ui::engine_settings::ScreenSize> Window::offered_sizes() const {
    return {};
}

oa::platform::display_modes::Size Window::size() const {
    oa::platform::display_modes::Size result{};
    return result;
}

bool Window::full_screen() const {
    return false;
}

oa::ui::engine_settings::AccelerationStatus
Window::acceleration(oa::ui::engine_settings::Renderer) const {
    return {};
}

void Window::forget_drawn() {
}

uint32_t Window::texture_limit() const {
    return 0;
}

CardPort Window::card() {
    return {};
}

oa::ui::kit::Viewport Window::canvas() const {
    return {};
}

void Window::resize(oa::ui::engine_settings::ScreenSize) {
}

oa::app::GameWindow* Window::shell() const {
    return nullptr;
}

PresentedFrame Window::presented() const {
    return {};
}

void Window::draw_over(const WindowLayer&) {
}

bool Window::show_cursor(uint64_t, const oa::app::HardwareCursorPicture*) {
    return false;
}

bool Window::show_default_cursor() {
    return false;
}

bool Window::holds_cursor(uint64_t) const {
    return false;
}

SystemPointer Window::system_pointer() const {
    return {};
}

void Window::place_system_pointer(int32_t, int32_t) {
}

void Window::accept_text(bool) {
}

bool Window::pump(uint32_t) {
    return false;
}

void Window::read_menu(const oa::ui::kit::DisplayList&, int) {
}

bool Window::pump(uint32_t, std::vector<MenuEvent>&, bool*) {
    return false;
}

bool Window::take_keyboard_change() {
    return false;
}

bool Window::take_focus_change(bool&) {
    return false;
}

void Window::hold_pointer(bool) {
}

Window::PointerPlace Window::pointer_place() const {
    return {};
}

bool Window::input_focus() const {
    return false;
}

std::string Window::push(const std::vector<oa::app::automation::InputEvent>&) {
    return "This build opens no window.";
}

void Window::present(
    const oa::kingdoms::present::surface::Frame&,
    bool,
    const std::filesystem::path*,
    const CursorOver*,
    const BattleShown*
) {
}

bool Window::start_copying(oa::ui::frontend_renderer::Surface*) {
    return false;
}

void Window::stop_copying(const oa::ui::frontend_renderer::Surface*) {
}

bool Window::has_keyboard() const noexcept {
    return true;
}

uint64_t Window::present_wait_ns() const noexcept {
    return 0;
}

uint32_t Window::frame_rate() const noexcept {
    return 0;
}

RenderAdapter Window::render_adapter() const {
    return {};
}

void Window::read_display(oa::app::frame_pacing::FrameStatsDisplay&) const {
}

oa::app::WebAddressOpener Window::install_web_links(bool, std::vector<std::string>&) {
    return {};
}

void Window::release_pointer() {
}

void Window::show_folder(const std::filesystem::path&, const oa::app::FolderOpenerHooks*) {
}

void Window::finish_capture() {
}

void Window::close() noexcept {
}

} // namespace oa::kingdoms::app
