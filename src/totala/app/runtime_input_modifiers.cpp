// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The modifier keys as each use reads them: the keyboard's, the touch
// dispatch's pulse, the touch latch that gives Shift to that use and the pad's
// FORCE that gives Ctrl to orders and selection; the pointer key word kept
// in step with a latch; keys pressed for the touch controls; the Cmd
// alternates of a hardware keyboard; the keypad's Enter as Return; haptics, on the platform's device and
// the gamepad in use (docs/touch-controls.md, docs/controllers.md); and the
// keys, buttons and modifier keys held, the devices' and the automation
// endpoint's (device_state.hpp). This is the one place the engine reads
// SDL_GetModState(), SDL_GetKeyboardState() and SDL_GetMouseState().
#include "oa/app/runtime.hpp"
#include "console_actions.hpp"
#include "device_state.hpp"
#include "touch_state.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/sim/gameplay_input/input.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/pad_controls.hpp"
#include "oa/ui/touch_hud.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>

namespace oa::app {
namespace {

/// What the automation endpoint holds down (device_state.hpp).
struct EndpointHeld {
    std::array<bool, SDL_SCANCODE_COUNT> keys{}; ///< by scancode
    SDL_MouseButtonFlags buttons{};              ///< SDL_BUTTON_MASK bits
};

/// Returns what the automation endpoint holds down, for the process.
///
/// @return the one record, made on first use
EndpointHeld& endpoint_held() noexcept {
    static EndpointHeld held;
    return held;
}

/// The queued key events a read of a key looks through, from the front of
/// SDL's queue.
constexpr std::size_t kQueuedKeyEventsRead = 64;

/// A modifier key and the modifier bit it holds.
struct ModifierKey {
    SDL_Scancode scancode{}; ///< the key
    SDL_Keymod modifier{};   ///< the bit it holds
};

/// The modifier keys, each with the bit SDL_GetModState() gives while it is down.
constexpr ModifierKey kModifierKeys[] = {
    {SDL_SCANCODE_LSHIFT, SDL_KMOD_LSHIFT},
    {SDL_SCANCODE_RSHIFT, SDL_KMOD_RSHIFT},
    {SDL_SCANCODE_LCTRL, SDL_KMOD_LCTRL},
    {SDL_SCANCODE_RCTRL, SDL_KMOD_RCTRL},
    {SDL_SCANCODE_LALT, SDL_KMOD_LALT},
    {SDL_SCANCODE_RALT, SDL_KMOD_RALT},
    {SDL_SCANCODE_LGUI, SDL_KMOD_LGUI},
    {SDL_SCANCODE_RGUI, SDL_KMOD_RGUI},
};

/// One Cmd alternate of a hardware keyboard: the key typed with Cmd and the key it stands for.
struct CommandAlternate {
    SDL_Keycode typed{};     ///< the key typed with Cmd
    SDL_Keycode key{};       ///< the key it stands for
    SDL_Scancode scancode{}; ///< that key's scancode
};

/// The Cmd alternates of a keyboard without Escape, F-keys or Pause (a tablet's).
constexpr CommandAlternate kCommandAlternates[] = {
    {SDLK_PERIOD, SDLK_ESCAPE, SDL_SCANCODE_ESCAPE},
    {SDLK_1, SDLK_F1, SDL_SCANCODE_F1},
    {SDLK_2, SDLK_F2, SDL_SCANCODE_F2},
    {SDLK_3, SDLK_F3, SDL_SCANCODE_F3},
    {SDLK_4, SDLK_F4, SDL_SCANCODE_F4},
    {SDLK_P, SDLK_PAUSE, SDL_SCANCODE_PAUSE},
};

/// Returns the gamepad's feel for a haptic moment.
///
/// @param kind the moment
/// @return the feel the pad plays for it
oa::ui::pad_controls::Feel pad_feel_of(Haptic kind) noexcept {
    namespace pc = oa::ui::pad_controls;
    switch (kind) {
    case Haptic::hold_started:
        return pc::Feel::hold_started;
    case Haptic::box_started:
        return pc::Feel::box_started;
    case Haptic::site_refused:
        return pc::Feel::site_refused;
    case Haptic::queue_reduced:
        return pc::Feel::queue_reduced;
    }
    return pc::Feel::hold_started;
}

} // namespace

namespace device_state {

bool key_held(SDL_Scancode scancode) noexcept {
    if (scancode <= SDL_SCANCODE_UNKNOWN || scancode >= SDL_SCANCODE_COUNT)
        return false;
    // The devices and the endpoint change a key's state as its event is
    // queued, so while the events of one batch are handled, a key let go
    // or pressed later in the batch already reads so. The first event for
    // the key still queued tells its state as of the event being handled:
    // down before its release or its repeat, up before its press.
    std::array<SDL_Event, kQueuedKeyEventsRead> queued{};
    const int queued_count = SDL_PeepEvents(
        queued.data(),
        static_cast<int>(queued.size()),
        SDL_PEEKEVENT,
        SDL_EVENT_KEY_DOWN,
        SDL_EVENT_KEY_UP
    );
    for (int index = 0; index < queued_count; ++index) {
        const SDL_KeyboardEvent& key = queued[static_cast<std::size_t>(index)].key;
        if (key.scancode == scancode)
            return !key.down || key.repeat;
    }
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    return endpoint_held().keys[scancode] ||
           (keys != nullptr && static_cast<int>(scancode) < count && keys[scancode]);
}

SDL_MouseButtonFlags buttons_held() noexcept {
    return SDL_GetMouseState(nullptr, nullptr) | endpoint_held().buttons;
}

SDL_Keymod modifiers_held() noexcept {
    auto modifiers = static_cast<uint32_t>(SDL_GetModState());
    for (const auto& key : kModifierKeys)
        if (endpoint_held().keys[key.scancode])
            modifiers |= key.modifier;
    return static_cast<SDL_Keymod>(modifiers);
}

void hold_key(SDL_Scancode scancode, bool down) noexcept {
    if (scancode > SDL_SCANCODE_UNKNOWN && scancode < SDL_SCANCODE_COUNT)
        endpoint_held().keys[scancode] = down;
}

void hold_buttons(SDL_MouseButtonFlags buttons) noexcept {
    endpoint_held().buttons = buttons;
}

} // namespace device_state

SDL_Keymod Runtime::input_modifiers(ModifierUse use) const {
    auto modifiers = static_cast<uint32_t>(device_state::modifiers_held());
    if (const auto* state = touch_state_if_made(); state != nullptr)
        modifiers |= state->dispatch.pulse;
    // The role is read before the latch and FORCE, so those still add their bits.
    apply_binding_roles(modifiers, use);
    if (virtual_shift(use))
        modifiers |= SDL_KMOD_LSHIFT;
    // FORCE is the pad's Ctrl for clicks, never for the keys the pad presses.
    if ((use == ModifierUse::order || use == ModifierUse::selection) && pad_force_held())
        modifiers |= SDL_KMOD_LCTRL;
    // Sticky modifiers apply to every use, including the keyboard. During an
    // event they stay as they were when the event began.
    const uint8_t sticky = sticky_modifier_bits();
    namespace keys = oa::ui::key_bindings;
    if ((sticky & keys::ctrl) != 0)
        modifiers |= SDL_KMOD_LCTRL;
    if ((sticky & keys::shift) != 0)
        modifiers |= SDL_KMOD_LSHIFT;
    if ((sticky & keys::alt) != 0)
        modifiers |= SDL_KMOD_LALT;
    if ((sticky & keys::meta) != 0)
        modifiers |= SDL_KMOD_LGUI;
    return static_cast<SDL_Keymod>(modifiers);
}

bool Runtime::virtual_shift(ModifierUse use) const {
    const auto* state = touch_state_if_made();
    if (state == nullptr)
        return false;
    namespace hud = oa::ui::touch_hud;
    const auto& latches = state->hud.latches;
    switch (use) {
    case ModifierUse::keyboard:
        return false;
    case ModifierUse::selection:
        return latches.active(hud::Latch::add);
    case ModifierUse::order:
        return latches.active(hud::Latch::queue);
    case ModifierUse::build_button:
        return latches.active(hud::Latch::times_five);
    }
    return false;
}

void Runtime::refresh_pointer_modifiers() {
    if (screen_ != Screen::match || !match_ || match_paused_ || match_finished_)
        return;
    namespace input = oa::sim::gameplay_input;
    auto& game = match_->state().game;
    const auto modifiers = input_modifiers(ModifierUse::order);
    uint32_t keys =
        game.pointer_state[2] & ~(input::pointer_key_shift | input::pointer_key_control);
    if ((modifiers & SDL_KMOD_SHIFT) != 0)
        keys |= input::pointer_key_shift;
    if ((modifiers & SDL_KMOD_CTRL) != 0)
        keys |= input::pointer_key_control;
    game.pointer_state[2] = keys;
}

void Runtime::press_match_action(std::string_view action) {
    if (screen_ != Screen::match || !match_ || action.empty())
        return;
    // A hack's action stands in for the one it replaces while that hack is on, as a key of the
    // replaced action is answered. The registry lists actions by id, so the first such hack wins.
    std::string_view id = action;
    for (const oa::data::input_actions::Action& entry : oa::data::input_actions::actions()) {
        if (entry.replaces != action)
            continue;
        bool hack_on = false;
        for (const std::string_view hack_source : entry.source)
            hack_on = hack_on || key_binding_hack(hack_source);
        if (!hack_on)
            continue;
        id = entry.id;
        break;
    }
    namespace keys = oa::ui::key_bindings;
    keys::ActionEvent pressed;
    pressed.action = id;
    pressed.phase = keys::Phase::pressed;
    // These run before chat and before a pause, as a key of each one does.
    const bool early = id == "game.kill-board" || id == "game.resource-panel" ||
                       id == "game.unit-info" || id == "game.pin-unit" || id == "game.menu" ||
                       id == "camera.next-report" || id == "game.clear-messages" ||
                       id == "game.pause" || id == "game.screenshot";
    if (early) {
        std::ignore = handle_match_action(pressed);
        return;
    }
    if (chat_composing_ && !match_question_open()) {
        if (id == "chat.cancel" || id == "chat.send")
            std::ignore = handle_match_action(pressed);
        return;
    }
    // Alone the allies menu's action opens the game menu, as its key does.
    if (id == "game.team-menu" && handle_match_action(pressed))
        return;
    // The console's actions come before a pause, so a shared game's allies menu still opens.
    if (const std::optional<uint32_t> hotkey = console_code(id);
        hotkey && match_console() != nullptr) {
        run_console_hotkey(*hotkey);
        return;
    }
    if (id == "game.back") {
        std::ignore = handle_match_action(pressed);
        return;
    }
    if (match_paused_)
        return;
    std::ignore = handle_match_action(pressed);
}

void Runtime::remap_command_key(SDL_Event& event) const {
    if (event.type != SDL_EVENT_KEY_DOWN && event.type != SDL_EVENT_KEY_UP)
        return;
    if ((event.key.mod & SDL_KMOD_GUI) == 0)
        return;
    // Mac keyboards have no Pause key. Cmd+P keeps that function available
    // during a match without touch controls; Cmd+digits retain build pages.
    bool desktop_pause = false;
#if defined(__APPLE__)
    desktop_pause = screen_ == Screen::match && event.key.key == SDLK_P &&
                    (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT)) == 0;
#endif
    if (!touch_controls_active() && !desktop_pause)
        return;
    for (const auto& alternate : kCommandAlternates) {
        if (event.key.key != alternate.typed)
            continue;
        event.key.key = alternate.key;
        event.key.scancode = alternate.scancode;
        event.key.mod = static_cast<SDL_Keymod>(event.key.mod & ~SDL_KMOD_GUI);
        return;
    }
}

void Runtime::remap_keypad_enter(SDL_Event& event) noexcept {
    if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
        event.key.key == SDLK_KP_ENTER)
        event.key.key = SDLK_RETURN;
}

void Runtime::play_haptic(oa::app::Haptic kind) const {
    // The gamepad in use plays it too, by its own Haptics setting.
    if (pad_used())
        play_pad_feel(pad_feel_of(kind));
    // The Touch setting as the dispatcher last read it; haptics are on
    // by default.
    if (const auto* state = touch_state_if_made();
        state != nullptr && !state->dispatch.settings.haptics)
        return;
    const auto& hooks = oa::app::platform_hooks();
    if (hooks.haptic != nullptr)
        hooks.haptic(hooks.context, kind);
}

} // namespace oa::app
