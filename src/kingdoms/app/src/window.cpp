// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window, through the shell's renderer host.

#include "window.hpp"
#include "window_parts.hpp"

#include "device_events.hpp"

#include "oa/app/shell/acceleration_status.hpp"
#include "oa/app/shell/capture_error.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/app/shell/screen_size.hpp"
#include "oa/app/shell/web_link.hpp"
#include "oa/app/shell/video_capture.hpp"
#include "oa/app/shell/window_stats.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/app/shell/xrgb_conversion.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/present/output.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/memory_status.hpp"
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

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::kingdoms::app {
namespace {

namespace display_modes = oa::platform::display_modes;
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

/// The cursor's 1-5-5-5 picture with its colour key, sharing the picture's
/// pixels; null when SDL refuses it.
[[nodiscard]] std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>
cursor_surface(const present::surface::Frame& picture) {
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurfaceFrom(
            picture.width(),
            picture.height(),
            SDL_PIXELFORMAT_XRGB1555,
            output::FrameAccess::pixels(picture),
            output::FrameAccess::pitch(picture)
        ),
        SDL_DestroySurface
    );
    if (surface &&
        !SDL_SetSurfaceColorKey(surface.get(), true, present::palette::transparent_sample))
        surface.reset();
    return surface;
}

/// Fills a part of a texture the frame's size from the frame, through the
/// shell's frame conversion. A 5-6-5 texture takes the game's own 5-6-5
/// words; any other takes each channel widened.
///
/// @param frame the frame
/// @param format the texture's pixels
/// @param part the part's rectangle in the texture, inside the frame
/// @param[out] pixels the part's first row
/// @param pitch bytes from one row of `pixels` to the next
void fill_part(
    const oa::kingdoms::present::surface::Frame& frame,
    SDL_PixelFormat format,
    const SDL_Rect& part,
    uint8_t* pixels,
    int pitch
) {
    const bool narrow = format == SDL_PIXELFORMAT_RGB565;
    const auto convert =
        narrow ? oa::app::convert_frame_rgb565_rect : oa::app::convert_frame_xrgb_rect;
    convert(
        reinterpret_cast<const uint8_t*>(frame.pixels()),
        static_cast<std::size_t>(frame.stride()) * sizeof(uint16_t),
        narrow ? oa::app::FramePixelFormat::rgb1555_rgb565
               : oa::app::FramePixelFormat::rgb1555_display,
        {},
        static_cast<uint32_t>(part.x),
        static_cast<uint32_t>(part.y),
        static_cast<uint32_t>(part.w),
        static_cast<uint32_t>(part.h),
        pixels,
        static_cast<std::size_t>(pitch),
        nullptr,
        nullptr
    );
}

/// Writes a kept picture into a part of a premultiplied ARGB texture at half
/// strength, where the frame lets the card's picture show.
///
/// @param frame the frame over the card's picture
/// @param fade the kept picture
/// @param part the part's rectangle in the texture, inside the frame
/// @param[in,out] pixels the part's first row
/// @param pitch bytes from one row of `pixels` to the next
void fill_faded(
    const oa::kingdoms::present::surface::Frame& frame,
    const CardFade& fade,
    const SDL_Rect& part,
    uint8_t* pixels,
    int pitch
) {
    constexpr uint32_t channel = 0xff, half_opaque = 0x80000000;
    constexpr uint32_t red_shift = 16, green_shift = 8, blue_shift = 0;
    const int right = std::min(part.x + part.w, fade.x + fade.width);
    const int bottom = std::min(part.y + part.h, fade.y + fade.height);
    for (int y = std::max(part.y, fade.y); y < bottom; ++y) {
        const auto* under = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        const auto* from =
            fade.samples.data() + static_cast<std::ptrdiff_t>(y - fade.y) * fade.width;
        auto* row = pixels + static_cast<std::ptrdiff_t>(y - part.y) * pitch;
        for (int x = std::max(part.x, fade.x); x < right; ++x) {
            const uint16_t sample = from[x - fade.x];
            if (under[x] != 0 || sample == 0)
                continue;
            const uint32_t colour = output::display_colour(sample);
            uint32_t mixed = half_opaque;
            for (const uint32_t shift : {red_shift, green_shift, blue_shift})
                mixed |= ((colour >> shift & channel) / 2) << shift;
            std::memcpy(
                row + static_cast<std::ptrdiff_t>(x - part.x) *
                          static_cast<std::ptrdiff_t>(sizeof mixed),
                &mixed,
                sizeof mixed
            );
        }
    }
}

/// The card's frame that fails under --fail-full-3d-check: late enough for
/// the battle to be in play.
constexpr uint32_t failing_card_frame = 10;

/// Returns the render policy's word for why the card stopped.
///
/// @param stop why, as the card says it
/// @return the reason the run keeps
policy::FullDrop card_drop(CardStop stop) {
    switch (stop) {
    case CardStop::function_test:
        return policy::FullDrop::function_test;
    case CardStop::memory:
        return policy::FullDrop::memory;
    case CardStop::refused:
        return policy::FullDrop::frame_refused;
    case CardStop::call:
    case CardStop::none:
        break;
    }
    return policy::FullDrop::card_failure;
}

} // namespace

oa::ui::key_bindings::KeyboardMap player_keyboard() {
    return oa::app::keyboard_in_use();
}

Window::Window() : parts_(std::make_unique<Parts>()) {
}

Window::~Window() {
    close();
}

void Window::open(
    const char* title,
    int32_t width,
    int32_t height,
    const oa::ui::settings::MenuDisplay& display,
    const WindowSettings& settings
) {
    Parts& parts = *parts_;
    // A close button sends its own event. Only the system should send Quit.
    if (!SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"))
        throw std::runtime_error("SDL last-window quit hint was rejected");
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
    parts.subsystems = SDL_INIT_VIDEO;
    parts.sdl_started = true;
    // Gamepads are optional. SDL sends one added event per connected pad.
    if (SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        parts.subsystems |= SDL_INIT_GAMEPAD;
    const auto report = display_modes::read_display(SDL_GetPrimaryDisplay());
    oa::app::FrameStartInputs inputs;
    inputs.preferences = settings.preferences;
    inputs.stored = settings.stored;
    inputs.fallback = {static_cast<uint16_t>(width), static_cast<uint16_t>(height)};
    if (settings.resolution != display_modes::Size{})
        inputs.resolution = settings.resolution;
    oa::app::WindowStartRequest request;
    const oa::app::WindowStart start = settings.policy.window_start(inputs, report, request);
    // The window's pixel density is fixed once it opens, by the rule and the
    // facts the other game's window opens with.
    oa::app::DensityRequest density;
    density.flag = settings.density.flag;
    density.platform_native = settings.density.platform_native;
    density.asked = settings.density.asked;
    density.chosen = display.native_density;
    density.setting = settings.acceleration;
    density.unattended = settings.density.unattended;
    density.capture = settings.density.capture;
    SDL_WindowFlags flags = oa::app::game_window_flags(
        start.full_screen, oa::app::decide_window_density(density).native
    );
    if (!display.framed)
        flags |= SDL_WINDOW_BORDERLESS;
    parts.full_screen = {};
    oa::app::OpenRequest open;
    open.flags = flags;
    oa::app::PlaceBinding place;
    place.preferences = settings.preferences;
    place.remember = settings.remember;
    place.first = oa::app::FirstPlace::held;
    place.request = request;
    place.full_screen = &parts.full_screen;
    place.desktop = oa::app::reported_desktop_size(report);
    place.steam_game_mode = oa::platform::running_in_steam_game_mode();
    open.place = place;
    open.host = &parts.host;
    open.records = settings.records;
    open.reader = settings.reader;
    parts.game.open(title, start, open);
    parts.window = parts.game.window();
    parts.battle_renderer = settings.battle_renderer;
    parts.display = display;
    parts.last_present = 0;
    parts.memory = oa::platform::read_machine_traits().memory;
    parts.guard = policy::make_memory_guard(parts.memory);
    (void)parts.game.set_vsync(display.sync);
    // The game draws the pointer's cursor into its frame.
    if (!SDL_HideCursor())
        throw std::runtime_error(std::string("SDL_HideCursor: ") + SDL_GetError());
    // The capture takes SDL's sound before the game starts its own.
    if (!settings.capture.empty()) {
        int across{};
        int down{};
        if (!SDL_GetWindowSizeInPixels(parts.window, &across, &down))
            throw std::runtime_error(std::string("SDL window size: ") + SDL_GetError());
        oa::app::prepare_capture_audio(settings.capture);
        parts.capture = std::make_unique<oa::app::VideoCapture>(settings.capture, across, down);
    }
}

void Window::tell_pointer() noexcept {
    parts_->game.tell_pointer();
}

void Window::configure(const oa::ui::settings::MenuDisplay& display) {
    Parts& parts = *parts_;
    if (parts.display.framed != display.framed)
        (void)SDL_SetWindowBordered(parts.window, display.framed);
    if (parts.display.sync != display.sync)
        (void)parts.game.set_vsync(display.sync);
    parts.display = display;
}

std::vector<oa::ui::engine_settings::ScreenSize> Window::offered_sizes() const {
    return oa::app::offered_screen_sizes(
        display_modes::read_display(SDL_GetDisplayForWindow(parts_->window)),
        full_screen() ? display_modes::Use::full_screen : display_modes::Use::window,
        display_modes::smallest_size.height
    );
}

display_modes::Size Window::size() const {
    return oa::app::shown_frame_size(parts_->window, parts_->full_screen);
}

bool Window::full_screen() const {
    return (SDL_GetWindowFlags(parts_->window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void Window::Parts::fill_tier(
    policy::TierInputs& inputs, oa::ui::engine_settings::Renderer asked
) const {
    // The host reads the renderer as it makes one. The rest it learns only
    // where it chooses the tier, which this game's battle does for itself.
    const bool named = battle_renderer != nullptr && battle_renderer->named;
    const auto level = oa::ui::engine_settings::renderer_info(asked).acceleration;
    inputs.renderer = host.renderer() != nullptr;
    inputs.memory = memory;
    inputs.render_driver_named = host.named();
    const char* driver = SDL_GetCurrentVideoDriver();
    inputs.virtual_video_driver = policy::windowless_video_driver(driver ? driver : "");
    inputs.setting = level;
    inputs.flag = policy::acceleration_flag(named ? std::optional(level) : std::nullopt);
    inputs.force_capable = battle_renderer != nullptr && battle_renderer->force_capable;
}

oa::ui::engine_settings::AccelerationStatus
Window::acceleration(oa::ui::engine_settings::Renderer asked) const {
    const auto& host = parts_->host;
    using oa::ui::engine_settings::Renderer;
    const auto& wanted = oa::ui::engine_settings::renderer_info(asked);
    // Software is drawn by the processor whatever drew last.
    const auto active = asked == Renderer::software ? std::optional(asked) : parts_->last_drawn;
    policy::TierInputs inputs = host.tier_inputs();
    parts_->fill_tier(inputs, asked);
    const auto tier_of = [](const oa::ui::engine_settings::RendererInfo& renderer) {
        return renderer.can.draws_on_card ? policy::RenderTier::full
               : renderer.can.uses_card   ? policy::RenderTier::accelerated
                                          : policy::RenderTier::standard;
    };
    // Before a battle is drawn the row says what the next one is drawn with:
    // the tier the facts choose. The card's own test waits for that battle,
    // and does not count against the renderer until it has run.
    const auto next = policy::decide_render_tier(inputs);
    const auto tier = active ? tier_of(oa::ui::engine_settings::renderer_info(*active))
                      : next.reason == policy::TierReason::function_test_due ? tier_of(wanted)
                                                                             : next.tier;
    auto facts = oa::app::tier_acceleration_facts(inputs, host.start_rung(), tier);
    facts.renderer_asked = asked;
    facts.renderer_active = active;
    // The Enhanced anti-aliasing row says what the card drew the last battle
    // frame with.
    if (active == Renderer::full_3d) {
        constexpr uint32_t most = std::numeric_limits<uint8_t>::max();
        facts.full_supersample_drawn =
            static_cast<uint8_t>(std::min(parts_->card.counts().supersample, most));
        facts.full_supersample = std::max<uint8_t>(1, facts.full_supersample_drawn);
    }
    // Software takes over here where the card stops, not Hardware 2D, so
    // what stopped Full 3D is what keeps the card out of use.
    using policy::FullDrop;
    facts.engine_error |=
        inputs.full_drop == FullDrop::card_failure || inputs.full_drop == FullDrop::frame_refused;
    facts.memory_dropped |= inputs.full_drop == FullDrop::memory;
    facts.trial_unwritten |= inputs.full_drop == FullDrop::trial_unwritten;
    host.fill_record_facts(facts);
    return oa::app::report_acceleration(facts).status;
}

void Window::forget_drawn() {
    parts_->last_drawn.reset();
}

uint32_t Window::texture_limit() const {
    return parts_->host.texture_limit();
}

bool Window::Parts::card_ready() {
    auto& inputs = host.tier_inputs();
    fill_tier(inputs, oa::ui::engine_settings::Renderer::full_3d);
    const auto step = policy::step_tier(inputs, card.is_open(), host.function_test_hooks());
    if (step.decision.tier != policy::RenderTier::full)
        return false;
    // The trial of the card's first use stands before anything is drawn on
    // it, so that a crash in the test or the first frames outlives the run.
    if (!host.begin_path(oa::app::renderer_state::AcceleratedPath::full)) {
        drop_card(
            {CardStop::memory, std::string(oa::app::path_trial_unwritten_reason)},
            policy::FullDrop::trial_unwritten
        );
        return false;
    }
    if (card.is_open())
        return true;
    auto opened = open_card();
    if (opened.stop != CardStop::none && take_card_failure(opened)) {
        opened = open_card();
        if (opened.stop != CardStop::none)
            std::ignore = take_card_failure(opened);
    }
    return opened.stop == CardStop::none;
}

CardResult Window::Parts::open_card() {
    return card.open(
        host.renderer(),
        host.texture_limit(),
        host.facts().renderer == oa::platform::render_probe::software_renderer,
        {this,
         [](void* context, uint64_t bytes) {
             oa::platform::SystemMemorySample sample{};
             (void)oa::platform::sample_system_memory(&sample);
             return policy::memory_guard_allows(
                 static_cast<const Parts*>(context)->guard, sample, bytes
             );
         },
         [](void*, const std::string& line) {
             std::cout << oa::app::graphics_log_prefix << line << '\n' << std::flush;
         }}
    );
}

void Window::Parts::follow_card(bool turned) {
    const bool on_card = turned && !card_presentation_refused && battle_renderer != nullptr &&
                         battle_renderer->live.texture != nullptr && host.card_device() != nullptr;
    // The new renderer places the frame, and the events over it, as the old
    // one did until the next present.
    int width{};
    int height{};
    SDL_RendererLogicalPresentation mode{};
    const bool placed = host.renderer() != nullptr &&
                        SDL_GetRenderLogicalPresentation(host.renderer(), &width, &height, &mode);
    std::string error;
    const auto change = host.follow_presentation(on_card, [this] { drop_textures(); }, error);
    if (change == oa::app::PresentationChange::none)
        return;
    if (change == oa::app::PresentationChange::refused)
        refuse_card_presentation(error);
    card_facts.reset();
    if (host.presenting_on_card())
        card_facts = oa::platform::render_probe::describe(
            host.renderer(), oa::platform::render_probe::AdapterRead::read
        );
    if (placed)
        std::ignore = SDL_SetRenderLogicalPresentation(host.renderer(), width, height, mode);
    std::ignore = game.set_vsync(display.sync);
    pixelart.reset();
}

void Window::Parts::refuse_card_presentation(const std::string& reason) {
    card_presentation_refused = true;
    std::cout << oa::app::graphics_log_prefix << "the 3D view's pictures are read back: " << reason
              << '\n'
              << std::flush;
}

bool Window::Parts::take_card_failure(const CardResult& failure) {
    if (!host.presenting_on_card() || failure.stop == CardStop::memory ||
        failure.stop == CardStop::refused) {
        drop_card(failure, card_drop(failure.stop));
        return false;
    }
    refuse_card_presentation(failure.reason);
    follow_card(false);
    return true;
}

void Window::Parts::drop_card(const CardResult& failure, policy::FullDrop drop) {
    std::cout << "open-annihilation: graphics: the card stopped drawing the battle ("
              << failure.reason << "); Software draws it from now on\n"
              << std::flush;
    if (failure.stop == CardStop::call) {
        oa::app::renderer_state::Strike strike;
        strike.stage = oa::app::renderer_state::StrikeStage::card;
        strike.call = oa::app::failing_call_name(failure.reason);
        std::ignore = host.note_running_failure(strike);
    }
    auto& inputs = host.tier_inputs();
    if (inputs.full_drop == policy::FullDrop::none)
        inputs.full_drop = drop;
    // Another path's stage stands.
    const auto& sentinel = host.records().sentinel();
    if (sentinel && sentinel->stage == oa::app::renderer_state::SentinelStage::path &&
        sentinel->path == oa::app::renderer_state::AcceleratedPath::full)
        host.end_path_stage();
    over_card.reset();
    card.close();
}

CardPort Window::card() {
    return {
        parts_.get(),
        [](void* context) { return static_cast<Parts*>(context)->card_ready(); },
        [](void* context, bool turned) { static_cast<Parts*>(context)->follow_card(turned); },
        [](void* context, const CardView& view, CardCounts& counts) {
            auto& parts = *static_cast<Parts*>(context);
            CardResult result{};
            const bool asked = parts.battle_renderer != nullptr &&
                               parts.battle_renderer->fail_card &&
                               parts.card_frames == failing_card_frame;
            if (asked)
                result = {CardStop::call, "SDL_RenderGeometryRaw: failed as asked"};
            else
                result = parts.card.draw(view);
            ++parts.card_frames;
            counts = parts.card.counts();
            if (asked)
                parts.drop_card(result, card_drop(result.stop));
            else if (result.stop != CardStop::none)
                std::ignore = parts.take_card_failure(result);
            else if (!result.read_back.empty())
                // This picture was read back. The next frame's follow_card
                // puts the window back on the walk's renderer.
                parts.refuse_card_presentation(result.read_back);
            return result;
        },
        [](void* context, std::span<uint32_t> pixels) {
            auto& parts = *static_cast<Parts*>(context);
            if (parts.card.picture() == nullptr)
                return false;
            auto problem = parts.card.read_back(pixels);
            if (problem.empty())
                return true;
            std::ignore = parts.take_card_failure({CardStop::call, std::move(problem)});
            return false;
        },
        [](void* context) { return &static_cast<Parts*>(context)->host; },
        "SDL card executor",
        [](void* context) { static_cast<Parts*>(context)->card.drop_model_frames(); }
    };
}

oa::ui::kit::Viewport Window::canvas() const {
    const auto surface = oa::app::window_surface(parts_->window, parts_->host.renderer());
    const auto clear = oa::app::surface_safe_insets(parts_->window, surface);
    oa::ui::kit::Viewport canvas;
    canvas.width = surface.pixel_width;
    canvas.height = surface.pixel_height;
    canvas.density = surface.density;
    canvas.safe = {clear.left, clear.top, clear.right, clear.bottom};
    return canvas;
}

void Window::resize(oa::ui::engine_settings::ScreenSize size) {
    oa::app::apply_window_screen_size(parts_->window, parts_->full_screen, size);
}

oa::app::GameWindow* Window::shell() const {
    return &parts_->game;
}

PresentedFrame Window::presented() const {
    return parts_->shown;
}

void Window::draw_over(const WindowLayer& layer) {
    if (parts_->layer.drop != nullptr)
        parts_->layer.drop(parts_->layer.context);
    parts_->layer = layer;
}

bool Window::show_cursor(uint64_t identity, const oa::app::HardwareCursorPicture* picture) {
    return oa::app::set_hardware_cursor(parts_->cursors, identity, picture);
}

bool Window::show_default_cursor() {
    return SDL_SetCursor(SDL_GetDefaultCursor()) && SDL_ShowCursor();
}

bool Window::holds_cursor(uint64_t identity) const {
    return parts_->cursors.holds(identity);
}

SystemPointer Window::system_pointer() const {
    return {SDL_CursorVisible(), SDL_GetCursor() != SDL_GetDefaultCursor()};
}

void Window::place_system_pointer(int32_t x, int32_t y) {
    SDL_Window* window = parts_->window;
    SDL_Renderer* renderer = parts_->host.renderer();
    if (window == nullptr || renderer == nullptr)
        return;
    float left = 0.0f;
    float top = 0.0f;
    if (!oa::app::frame_to_window(
            renderer, static_cast<float>(x), static_cast<float>(y), &left, &top
        ))
        return;
    parts_->drop_warp = true;
    parts_->warp_x = left;
    parts_->warp_y = top;
    SDL_WarpMouseInWindow(window, left, top);
}

void Window::read_menu(const oa::ui::kit::DisplayList& buttons, int focus) {
    SDL_Window* window = parts_->window;
    if (!reader::announcements_open())
        return;
    parts_->game.ensure_reader();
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
    parts_->game.text_input(on);
}

void Window::Parts::drop_textures() noexcept {
    card.close();
    if (battle_renderer != nullptr && battle_renderer->live.drop_texture != nullptr)
        battle_renderer->live.drop_texture(battle_renderer->live.context);
    over_card.reset();
    texture.reset();
    if (layer.drop != nullptr)
        layer.drop(layer.context);
    pointer.reset();
}

void Window::Parts::release_live() noexcept {
    if (battle_renderer != nullptr && battle_renderer->live.release != nullptr)
        battle_renderer->live.release(battle_renderer->live.context);
}

void Window::Parts::remake() {
    // The textures go before the renderer is made again; the next present
    // makes them again and fills them.
    drop_textures();
    release_live();
    card_facts.reset();
    host.service();
    (void)game.set_vsync(display.sync);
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

void Window::Parts::draw_cursor_over(
    const CursorOver& over, const SDL_FRect& frame, int frame_width
) {
    SDL_Renderer* renderer = host.renderer();
    if (over.cursor == nullptr)
        return;
    if (!pointer) {
        const auto surface = cursor_surface(*over.cursor);
        pointer.reset(surface ? SDL_CreateTextureFromSurface(renderer, surface.get()) : nullptr);
        if (!pointer || !SDL_SetTextureScaleMode(pointer.get(), SDL_SCALEMODE_NEAREST))
            oa::app::throw_present_error("SDL cursor texture");
    }
    const float scale = frame.w > 0.0F ? frame.w / static_cast<float>(frame_width) : 1.0F;
    const SDL_FPoint tip =
        pointer_at
            ? SDL_FPoint{static_cast<float>(pointer_at->x), static_cast<float>(pointer_at->y)}
            : SDL_FPoint{
                  frame.x + static_cast<float>(over.pointer.x) * scale,
                  frame.y + static_cast<float>(over.pointer.y) * scale
              };
    const float width = static_cast<float>(over.cursor->width()) * scale;
    const float height = static_cast<float>(over.cursor->height()) * scale;
    const SDL_FRect place{
        std::floor(tip.x - width / 2), std::floor(tip.y - height / 2), width, height
    };
    if (!SDL_RenderTexture(renderer, pointer.get(), nullptr, &place))
        oa::app::throw_present_error("SDL cursor");
}

void Window::Parts::draw_over_card(
    const oa::kingdoms::present::surface::Frame& frame,
    const BattleShown& battle,
    SDL_ScaleMode scale_mode
) {
    SDL_Renderer* renderer = host.renderer();
    SDL_Texture* picture = card.picture();
    const float light = battle.dimmed ? 0.5F : 1.0F;
    if (!SDL_SetTextureScaleMode(picture, scale_mode) ||
        !SDL_SetTextureColorModFloat(picture, light, light, light))
        oa::app::throw_present_error("SDL battle texture");
    if (!battle.past.any()) {
        // No margin: the picture fills the frame, and nothing else is drawn here.
        if (!SDL_RenderTexture(renderer, picture, nullptr, nullptr))
            oa::app::throw_present_error("SDL battle texture");
    } else {
        // The side that was asked past the map is black. The picture moves by
        // the same margin the snapshot uses, and the clip stops it at the
        // battlefield so a panel drawn next is not cut.
        const SDL_FRect field{
            0.0F,
            0.0F,
            static_cast<float>(battle.card_width),
            static_cast<float>(battle.card_height)
        };
        const SDL_Rect clip{0, 0, battle.card_width, battle.card_height};
        float texture_width = 0.0F;
        float texture_height = 0.0F;
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) ||
            !SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) ||
            !SDL_RenderFillRect(renderer, &field) || !SDL_SetRenderClipRect(renderer, &clip) ||
            !SDL_GetTextureSize(picture, &texture_width, &texture_height))
            oa::app::throw_present_error("SDL battle texture");
        if (texture_width > 0.0F && texture_height > 0.0F && frame.width() > 0 &&
            frame.height() > 0) {
            const float scale_x = texture_width / static_cast<float>(frame.width());
            const float scale_y = texture_height / static_cast<float>(frame.height());
            const SDL_FRect source{0.0F, 0.0F, field.w * scale_x, field.h * scale_y};
            const SDL_FRect placed{
                static_cast<float>(battle.past.across()),
                static_cast<float>(battle.past.down()),
                field.w,
                field.h
            };
            if (!SDL_RenderTexture(renderer, picture, &source, &placed))
                oa::app::throw_present_error("SDL battle texture");
        }
        if (!SDL_SetRenderClipRect(renderer, nullptr))
            oa::app::throw_present_error("SDL battle texture");
    }
    // The panels' blends darken the battlefield here, under what they hide of it.
    if (!battle.shades.empty()) {
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND))
            oa::app::throw_present_error("SDL battle shade");
        constexpr float full = 255.0F;
        for (const auto& part : battle.shades) {
            const SDL_FRect place{
                static_cast<float>(part.x),
                static_cast<float>(part.y),
                static_cast<float>(part.width),
                static_cast<float>(part.height)
            };
            if (!SDL_SetRenderDrawColorFloat(
                    renderer,
                    static_cast<float>(part.colour[0]) / full * light,
                    static_cast<float>(part.colour[1]) / full * light,
                    static_cast<float>(part.colour[2]) / full * light,
                    static_cast<float>(part.opacity) / full
                ) ||
                !SDL_RenderFillRect(renderer, &place))
                oa::app::throw_present_error("SDL battle shade");
        }
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE))
            oa::app::throw_present_error("SDL battle shade");
    }
    // Premultiplied, so that no edge of the panels takes black from the
    // clear samples beside it when the frame is scaled.
    std::ignore = over_card.ensure(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        frame.width(),
        frame.height(),
        host.texture_limit(),
        SDL_BLENDMODE_BLEND_PREMULTIPLIED
    );
    over_card.upload([&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
        fill_part(frame, SDL_PIXELFORMAT_ARGB8888, part, pixels, pitch);
        const int right = std::min(part.x + part.w, battle.card_width);
        const int bottom = std::min(part.y + part.h, battle.card_height);
        for (int y = part.y; y < bottom; ++y) {
            const auto* samples = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
            auto* row = pixels + static_cast<std::ptrdiff_t>(y - part.y) * pitch;
            constexpr std::ptrdiff_t pixel_bytes = 4;
            for (int x = part.x; x < right; ++x)
                if (samples[x] == 0)
                    std::fill_n(row + (x - part.x) * pixel_bytes, pixel_bytes, uint8_t{});
        }
        for (const auto& fade : battle.fades)
            fill_faded(frame, fade, part, pixels, pitch);
    });
    oa::app::draw_frame(renderer, over_card, scale_mode);
}

void Window::present(
    const oa::kingdoms::present::surface::Frame& frame,
    bool changed,
    const std::filesystem::path* snapshot,
    const CursorOver* over,
    const BattleShown* battle
) {
    Parts& parts = *parts_;
    // Only a battle shows a turned view.
    if (battle == nullptr)
        parts.follow_card(false);
    try {
        parts.show(frame, changed, snapshot, over, battle);
    } catch (const oa::app::CaptureError&) {
        throw;
    } catch (const std::exception& error) {
        // A device that fails under the turned view leaves the walk's
        // renderer to go on with. A snapshot asked for is not passed over.
        if (!parts.host.presenting_on_card() || snapshot != nullptr)
            throw;
        parts.refuse_card_presentation(error.what());
        parts.follow_card(false);
    }
}

void Window::Parts::show(
    const oa::kingdoms::present::surface::Frame& frame,
    bool changed,
    const std::filesystem::path* snapshot,
    const CursorOver* over,
    const BattleShown* battle
) {
    SDL_Renderer* renderer = host.renderer();
    const int width = frame.width();
    const int height = frame.height();
    const bool on_card = battle != nullptr && battle->card_width > 0;
    // The renderer was made again since the battle was drawn, and its picture
    // went with the old one: the window keeps what it shows until the next.
    if (on_card && card.picture() == nullptr)
        return;
    const SDL_PixelFormat format = texture_format(host.opaque_format());
    if (on_card)
        uploaded = false;
    else if (
        texture.ensure(renderer, format, width, height, host.texture_limit(), SDL_BLENDMODE_NONE)
    )
        uploaded = false;
    if (!on_card && (changed || !uploaded)) {
        // Each part is a rectangle of the texture, which is the frame's size.
        texture.upload([&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
            fill_part(frame, format, part, pixels, pitch);
        });
        uploaded = true;
    }

    if (!game.set_presented_frame(display.scaling, width, height))
        oa::app::throw_present_error("SDL logical presentation");
    // The filter is found from the presentation's scale before the frame
    // begins: the first look at the pixel-art mode draws into a target of
    // its own.
    SDL_ScaleMode scale_mode = SDL_SCALEMODE_NEAREST;
    SDL_FRect placed{};
    if (SDL_GetRenderLogicalPresentationRect(renderer, &placed) && placed.w > 0.0F) {
        const double scale = static_cast<double>(placed.w) / static_cast<double>(width);
        const bool pixel_art =
            policy::frame_wants_pixelart(display.scaling, scale) && pixelart_works();
        scale_mode = oa::app::direct_scale_mode(
            policy::frame_filter(display.scaling, nullptr, pixel_art, scale)
        );
    }
    shown = {placed.x, placed.y, placed.w, placed.h, width, height};
    if (on_card) {
        game.draw_presented_frame(texture, scale_mode, nullptr, false);
        draw_over_card(frame, *battle, scale_mode);
    } else {
        game.draw_presented_frame(texture, scale_mode, nullptr, true);
    }
    if (over != nullptr && layer.present != nullptr) {
        // The layer's pixels are the window's: the frame's presentation is
        // set aside for it, then restored for the events that follow.
        if (!SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED))
            oa::app::throw_present_error("SDL logical presentation");
        layer.present(layer.context, placed);
        draw_cursor_over(*over, placed, width);
        if (!oa::app::set_frame_presentation(renderer, display.scaling, width, height))
            oa::app::throw_present_error("SDL logical presentation");
    }
    if (snapshot != nullptr) {
        const auto words = game.read_back();
        const bool written = words->w > 0 && words->h > 0 &&
                             oa::present::output::write_ppm_snapshot(
                                 *snapshot,
                                 static_cast<const uint8_t*>(words->pixels),
                                 static_cast<std::size_t>(words->pitch),
                                 words->w,
                                 words->h,
                                 oa::present::output::SnapshotFormat::xrgb8888
                             );
        if (!written)
            throw std::runtime_error("The snapshot could not be written.");
    }
    if (copy_into != nullptr)
        copy_picture(placed);
    if (capture)
        capture->add_frame(renderer);
    // Input can wake the event wait early. Count the work and the time
    // already spent waiting toward the interval between frames.
    const auto now = SDL_GetTicksNS();
    const auto due = last_present + SDL_SECONDS_TO_NS(1) / display.frame_rate;
    const bool early = last_present && now < due;
    if (early)
        SDL_DelayNS(due - now);
    last_present = SDL_GetTicksNS();
    present_wait = early ? last_present - now : 0;
    if (!SDL_RenderPresent(renderer))
        oa::app::throw_present_error("SDL_RenderPresent");
    if (battle != nullptr)
        last_drawn = battle->drawn;
    using oa::app::renderer_state::AcceleratedPath;
    host.note_presented_frame(on_card ? oa::app::path_bit(AcceleratedPath::full) : 0);
}

void Window::Parts::copy_picture(const SDL_FRect& placed) {
    const auto words = game.read_back();
    const SDL_Rect whole{0, 0, words->w, words->h};
    SDL_Rect part = oa::app::drawn_frame_rect(placed);
    if (!SDL_GetRectIntersection(&whole, &part, &part))
        return;
    constexpr std::size_t channels = 3;
    copy_into->width = static_cast<uint32_t>(part.w);
    copy_into->height = static_cast<uint32_t>(part.h);
    copy_into->rgb.resize(
        static_cast<std::size_t>(part.w) * static_cast<std::size_t>(part.h) * channels
    );
    auto* sample = copy_into->rgb.data();
    for (int y = part.y; y < part.y + part.h; ++y) {
        const auto* row = static_cast<const uint8_t*>(words->pixels) +
                          static_cast<std::ptrdiff_t>(y) * words->pitch;
        for (int x = part.x; x < part.x + part.w; ++x) {
            uint32_t word = 0;
            std::memcpy(&word, row + static_cast<std::ptrdiff_t>(x) * 4, sizeof word);
            *sample++ = static_cast<uint8_t>(word >> 16);
            *sample++ = static_cast<uint8_t>(word >> 8);
            *sample++ = static_cast<uint8_t>(word);
        }
    }
}

bool Window::start_copying(oa::ui::frontend_renderer::Surface* into) {
    if (parts_->copy_into != nullptr && parts_->copy_into != into)
        return false;
    parts_->copy_into = into;
    return true;
}

void Window::stop_copying(const oa::ui::frontend_renderer::Surface* into) {
    if (parts_->copy_into == into)
        parts_->copy_into = nullptr;
}

uint64_t Window::present_wait_ns() const noexcept {
    return parts_->present_wait;
}

uint32_t Window::frame_rate() const noexcept {
    return parts_->display.frame_rate;
}

RenderAdapter Window::render_adapter() const {
    const auto& host = parts_->host;
    RenderAdapter made{};
    if (host.renderer() == nullptr)
        return made;
    const auto& facts = parts_->card_facts ? *parts_->card_facts : host.facts();
    made.driver = facts.renderer;
    made.adapter = oa::app::stats_adapter_name(facts);
    made.memory =
        oa::app::stats_memory(oa::platform::render_probe::renderer_video_memory(host.renderer()));
    return made;
}

void Window::read_display(oa::app::frame_pacing::FrameStatsDisplay& display) const {
    oa::app::read_window_display(parts_->window, display);
}

oa::app::WebAddressOpener
Window::install_web_links(bool unwatched, std::vector<std::string>& requests) {
    const oa::app::WebLinkHooks hooks = oa::app::install_run_web_links(unwatched, requests);
    return {hooks.context, hooks.open};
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

void Window::finish_capture() {
    if (const auto capture = std::move(parts_->capture))
        capture->finish();
}

void Window::close() noexcept {
    Parts& parts = *parts_;
    // One not finished is given up while SDL still runs.
    parts.capture.reset();
    parts.drop_textures();
    parts.release_live();
    // The window is there even when its renderer could not be made.
    if (SDL_Window* const window = parts.game.window(); window != nullptr) {
        oa::app::remember_open_window(window);
        oa::app::set_window_place_watcher(nullptr);
        oa::app::release_pointer(window);
    }
    // A run that ends here leaves no trial behind for the next start.
    parts.game.show_next_wait();
    if (parts.host.renderer() != nullptr)
        parts.host.finish_records();
    parts.host.close();
    parts.game.detach_reader();
    // SDL restores its default cursor when the active cursor is freed.
    parts.cursors.clear();
    parts.game.close();
    parts.window = nullptr;
    // A switch may leave another owner of SDL's subsystems (for instance
    // audio while the runtime still tears down). Release our references first.
    if (parts.subsystems) {
        SDL_QuitSubSystem(parts.subsystems);
        parts.subsystems = 0;
    }
    // Finish SDL once nothing is left initialised but the video of a window
    // kept for the next part, whose hold on it is its own.
    const SDL_InitFlags kept = oa::app::window_parked() ? SDL_INIT_VIDEO | SDL_INIT_EVENTS : 0;
    if (parts.sdl_started && (SDL_WasInit(0) & ~kept) == 0) {
        oa::audio::settle_sound_output();
        oa::app::quit_sdl(0);
        parts.sdl_started = false;
    }
}

} // namespace oa::kingdoms::app
