// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window, through the shell's renderer host.

#include "window.hpp"
#include "window_parts.hpp"

#include "device_events.hpp"

#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/display_modes/sdl.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/render_probe.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/platform/screen_reader/speech.hpp"
#if !defined(OA_SCREEN_READER_COMPILED_OUT)
#include "oa/platform/screen_reader/tree.hpp"
#endif
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/kit/input.hpp"

#include <SDL3/SDL.h>

#include <deque>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::kingdoms::app {
namespace {

namespace policy = oa::app::render_policy;
namespace output = oa::kingdoms::present::output;
namespace reader = oa::platform::screen_reader;

/// The SDL format of a layer's texture. The frame's colours fill 32-bit
/// words or 5-6-5 samples; a three-byte layer, which the host gives only the
/// other game's front end, takes the 32-bit words too.
[[nodiscard]] SDL_PixelFormat texture_format(policy::LayerFormat format) noexcept {
    switch (format) {
    case policy::LayerFormat::rgb565:
        return SDL_PIXELFORMAT_RGB565;
    case policy::LayerFormat::argb8888:
        return SDL_PIXELFORMAT_ARGB8888;
    case policy::LayerFormat::rgb24:
    case policy::LayerFormat::xrgb8888:
        break;
    }
    return SDL_PIXELFORMAT_XRGB8888;
}

/// Reads back what the renderer drew over the whole window and writes it as
/// a binary PPM.
void write_read_back(SDL_Renderer* renderer, const std::filesystem::path& path) {
    // The whole window, in its own pixels: the logical presentation is set
    // aside for the read, and the next present sets it again.
    if (!SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED))
        throw std::runtime_error(std::string("SDL logical presentation: ") + SDL_GetError());
    SDL_Surface* drawn = SDL_RenderReadPixels(renderer, nullptr);
    if (drawn == nullptr)
        throw std::runtime_error(std::string("SDL_RenderReadPixels: ") + SDL_GetError());
    SDL_Surface* words = SDL_ConvertSurface(drawn, SDL_PIXELFORMAT_XRGB8888);
    SDL_DestroySurface(drawn);
    if (words == nullptr)
        throw std::runtime_error(std::string("SDL_ConvertSurface: ") + SDL_GetError());
    const bool written = output::write_picture(
        path,
        words->w,
        words->h,
        static_cast<const uint8_t*>(words->pixels),
        static_cast<std::size_t>(words->pitch)
    );
    SDL_DestroySurface(words);
    if (!written)
        throw std::runtime_error("The snapshot could not be written.");
}

} // namespace

Window::Window() : parts_(std::make_unique<Parts>()) {
}

Window::~Window() {
    close();
}

void Window::open(
    const char* title, int32_t width, int32_t height, const oa::ui::settings::MenuDisplay& display
) {
    Parts& parts = *parts_;
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
    parts.subsystems = SDL_INIT_VIDEO;
    parts.sdl_started = true;
    // Gamepads are optional. SDL sends one added event per connected pad.
    if (SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        parts.subsystems |= SDL_INIT_GAMEPAD;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (display.native_density)
        flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!display.framed)
        flags |= SDL_WINDOW_BORDERLESS;
    if (display.desktop)
        flags |= SDL_WINDOW_FULLSCREEN;
    parts.window = SDL_CreateWindow(title, width, height, flags);
    if (parts.window == nullptr)
        throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    parts.host.create(parts.window);
    parts.display = display;
    parts.last_present = 0;
    (void)SDL_SetRenderVSync(parts.host.renderer(), display.sync ? 1 : 0);
    // The game draws the pointer's cursor into its frame.
    if (!SDL_HideCursor())
        throw std::runtime_error(std::string("SDL_HideCursor: ") + SDL_GetError());
}

void Window::configure(const oa::ui::settings::MenuDisplay& display) {
    Parts& parts = *parts_;
    if (parts.display.desktop != display.desktop)
        (void)SDL_SetWindowFullscreen(parts.window, display.desktop);
    if (!display.desktop && (parts.display.desktop || parts.display.framed != display.framed))
        (void)SDL_SetWindowBordered(parts.window, display.framed);
    if (parts.display.sync != display.sync)
        (void)SDL_SetRenderVSync(parts.host.renderer(), display.sync ? 1 : 0);
    parts.display = display;
}

oa::platform::display_modes::DisplayReport Window::display() const {
    return oa::platform::display_modes::read_display(SDL_GetDisplayForWindow(parts_->window));
}

oa::platform::display_modes::Size Window::size() const {
    oa::platform::display_modes::Size result{};
    SDL_GetWindowSize(parts_->window, &result.width, &result.height);
    return result;
}

void Window::resize(oa::platform::display_modes::Size size) {
    if (size == oa::platform::display_modes::Size{})
        size = display().desktop.size;
    if (size.width > 0 && size.height > 0 &&
        !SDL_SetWindowSize(parts_->window, size.width, size.height))
        throw std::runtime_error(std::string("Window size: ") + SDL_GetError());
}

bool Window::show_cursor(const present::surface::Frame* picture) {
    if (!picture) {
        SDL_HideCursor();
        return false;
    }
    if (!parts_->cursor) {
        // SDL copies the 1-5-5-5 picture and its colour key into the cursor.
        const int width = picture->width();
        const int height = picture->height();
        auto* surface = SDL_CreateSurfaceFrom(
            width,
            height,
            SDL_PIXELFORMAT_XRGB1555,
            output::FrameAccess::pixels(*picture),
            output::FrameAccess::pitch(*picture)
        );
        if (!surface)
            return false;
        if (SDL_SetSurfaceColorKey(surface, true, present::palette::transparent_sample))
            parts_->cursor.reset(SDL_CreateColorCursor(surface, width / 2, height / 2));
        SDL_DestroySurface(surface);
    }
    return parts_->cursor && SDL_SetCursor(parts_->cursor.get()) && SDL_ShowCursor();
}

void Window::read_menu(const oa::ui::kit::DisplayList& buttons, int focus) {
    SDL_Window* window = parts_->window;
    if (!reader::announcements_open())
        return;
    if (reader::attached_to(window))
        reader::refresh_window(window);
    else if (!reader::attach_skipped(window))
        reader::note_attach_finished(window, reader::attach(window));
    const auto index = static_cast<std::size_t>(focus);
    if (reader::speech_where_bridge_cannot()) {
        if (index < buttons.controls.size()) {
            const auto& button = buttons.controls[index];
            reader::speak_focus(
                button.name, button.label, reader::role_words(reader::SpokenRole::button), {}
            );
        } else {
            reader::speak_focus({}, {}, {}, {});
        }
    }
#if !defined(OA_SCREEN_READER_COMPILED_OUT)
    if (!reader::active() || !reader::attached_to(window))
        return;
    oa::ui::kit::Interaction state;
    if (index < buttons.controls.size())
        state.focused = buttons.controls[index].id;
    const auto entries = oa::ui::kit::automation_entries(buttons, state);
    constexpr uint64_t first_button = reader::window_node + 1;
    for (const auto& action : reader::take_events()) {
        if (action.kind == reader::EventKind::press && action.node >= first_button &&
            action.node - first_button < entries.size()) {
            const auto& box = entries[static_cast<std::size_t>(action.node - first_button)].rect;
            parts_->reader_press =
                oa::ui::kit::Point{box.x + box.width / 2, box.y + box.height / 2};
            break;
        }
    }
    std::vector<reader::Node> nodes(1);
    nodes.reserve(1 + entries.size());
    auto& root = nodes.front();
    root.id = reader::window_node;
    root.role = reader::Role::window;
    root.label = SDL_GetWindowTitle(window);
    int width{}, height{};
    SDL_GetWindowSize(window, &width, &height);
    root.width = width;
    root.height = height;
    uint64_t focused = reader::window_node;
    SDL_Renderer* renderer = parts_->host.renderer();
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& button = entries[i];
        const auto& box = button.rect;
        float left{}, top{}, right{}, bottom{};
        if (!oa::app::frame_to_window(
                renderer, static_cast<float>(box.x), static_cast<float>(box.y), &left, &top
            ) ||
            !oa::app::frame_to_window(
                renderer,
                static_cast<float>(box.x + box.width),
                static_cast<float>(box.y + box.height),
                &right,
                &bottom
            ))
            continue;
        reader::Node node;
        node.id = first_button + i;
        node.role = reader::Role::button;
        node.label = button.label;
        node.description = button.description;
        node.tab_index = static_cast<int32_t>(i + 1);
        node.focused = button.focused;
        if (node.focused)
            focused = node.id;
        node.x = left;
        node.y = top;
        node.width = right - left;
        node.height = bottom - top;
        root.children.push_back(node.id);
        nodes.push_back(std::move(node));
    }
    reader::submit_tree(std::move(nodes), focused);
#endif
}

void Window::accept_text(bool on) {
    if (on == SDL_TextInputActive(parts_->window))
        return;
    if (on)
        (void)SDL_StartTextInput(parts_->window);
    else
        (void)SDL_StopTextInput(parts_->window);
}

void Window::Parts::remake() {
    // The texture goes before the renderer is made again; the next present
    // makes it again and fills it.
    texture.reset();
    host.service();
    (void)SDL_SetRenderVSync(host.renderer(), display.sync ? 1 : 0);
    pixelart.reset();
}

bool Window::Parts::pixelart_works() {
    if (pixelart)
        return *pixelart;
    SDL_Renderer* renderer = host.renderer();
    const char* name = renderer != nullptr ? SDL_GetRendererName(renderer) : nullptr;
    // The probe draws into a render target of its own: not on SDL's software
    // renderer, and not on Windows before Vista, whose drivers the other
    // game keeps to the plainest draws too.
    const bool software =
        name == nullptr || std::string_view(name) == oa::platform::render_probe::software_renderer;
    pixelart = !software && !oa::platform::running_on_windows_before_vista() &&
               oa::app::probe_pixelart(renderer, nullptr);
    return *pixelart;
}

void Window::present(
    const oa::kingdoms::present::surface::Frame& frame,
    bool changed,
    const std::filesystem::path* snapshot
) {
    Parts& parts = *parts_;
    SDL_Renderer* renderer = parts.host.renderer();
    const int width = frame.width();
    const int height = frame.height();
    const SDL_PixelFormat format = texture_format(parts.host.opaque_format());
    if (parts.texture.ensure(
            renderer, format, width, height, parts.host.texture_limit(), SDL_BLENDMODE_NONE
        ))
        parts.uploaded = false;
    if (changed || !parts.uploaded) {
        parts.texture.upload([&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
            if (format == SDL_PIXELFORMAT_RGB565)
                output::convert_rgb565(
                    frame, part.x, part.y, part.w, part.h, pixels, static_cast<std::size_t>(pitch)
                );
            else
                output::convert_xrgb(
                    frame, part.x, part.y, part.w, part.h, pixels, static_cast<std::size_t>(pitch)
                );
        });
        parts.uploaded = true;
    }

    if (!oa::app::set_frame_presentation(renderer, parts.display.scaling, width, height))
        oa::app::throw_present_error("SDL logical presentation");
    // The filter is found from the presentation's scale before the frame
    // begins: the first look at the pixel-art mode draws into a target of
    // its own.
    SDL_ScaleMode scale_mode = SDL_SCALEMODE_NEAREST;
    SDL_FRect placed{};
    if (SDL_GetRenderLogicalPresentationRect(renderer, &placed) && placed.w > 0.0F) {
        const double scale = static_cast<double>(placed.w) / static_cast<double>(width);
        const bool pixelart =
            policy::frame_wants_pixelart(parts.display.scaling, scale) && parts.pixelart_works();
        scale_mode = oa::app::direct_scale_mode(
            policy::frame_filter(parts.display.scaling, nullptr, pixelart, scale)
        );
    }
    // The bars beside the frame are black.
    if (!SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) || !SDL_RenderClear(renderer))
        oa::app::throw_present_error("SDL render");
    oa::app::draw_frame(renderer, parts.texture, scale_mode);
    if (snapshot != nullptr)
        write_read_back(renderer, *snapshot);
    // Input can wake the event wait early. Count the work and the time
    // already spent waiting toward the interval between frames.
    const auto now = SDL_GetTicksNS();
    const auto due = parts.last_present + SDL_SECONDS_TO_NS(1) / parts.display.frame_rate;
    if (parts.last_present && now < due)
        SDL_DelayNS(due - now);
    parts.last_present = SDL_GetTicksNS();
    if (!SDL_RenderPresent(renderer))
        oa::app::throw_present_error("SDL_RenderPresent");
}

void Window::release_pointer() {
    if (SDL_WasInit(SDL_INIT_VIDEO))
        (void)SDL_CaptureMouse(false);
}

void Window::show_folder(
    const std::filesystem::path& folder, const oa::app::FolderOpenerHooks* opener
) {
    (void)oa::app::open_folder(opener ? *opener : oa::app::system_folder_opener(), folder);
}

void Window::close() noexcept {
    Parts& parts = *parts_;
    parts.texture.reset();
    parts.pads.clear();
    parts.host.close();
    if (parts.window != nullptr) {
        if (reader::attached_to(parts.window))
            reader::detach();
        // SDL restores its default cursor when the active cursor is freed.
        parts.cursor.reset();
        SDL_DestroyWindow(parts.window);
        parts.window = nullptr;
    }
    // A switch may leave another owner of SDL's subsystems (for instance
    // audio while the runtime still tears down). Release our references and
    // finish SDL once nothing is left initialised.
    if (parts.subsystems) {
        SDL_QuitSubSystem(parts.subsystems);
        parts.subsystems = 0;
    }
    if (parts.sdl_started && !SDL_WasInit(0)) {
        oa::audio::settle_sound_output();
        SDL_Quit();
        parts.sdl_started = false;
    }
}

} // namespace oa::kingdoms::app
