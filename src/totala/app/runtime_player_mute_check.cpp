// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The .mute and .unmute lines (ui.player-mute) typed on the keyboard in a
// running match: in the chat line and in the silent player's window they are
// answered here and go to no other machine, and a muted player's chat stays
// out of the message log.
#include "oa/app/runtime.hpp"
#include "oa/sim/messages.hpp"
#include "oa/ui/console/console.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

/// Seconds the silent player's window counts down from.
constexpr uint32_t kSilentSeconds = 120;

void require(bool ok, const std::string& what) {
    if (!ok)
        throw std::runtime_error("player mute check: " + what);
}

/// Puts the extension's hooks back as the check ends, failed or not.
struct ExtensionGuard {
    Extension& live;
    Extension saved;

    explicit ExtensionGuard(Extension& extension) : live(extension), saved(extension) {}

    ~ExtensionGuard() { live = saved; }

    ExtensionGuard(const ExtensionGuard&) = delete;
    ExtensionGuard& operator=(const ExtensionGuard&) = delete;
};

} // namespace

void Runtime::check_player_mute() {
    namespace messages = oa::sim::messages;
    start_benchmark_skirmish();
    require(ui_rules().player_mute.enabled, "needs a profile with ui.player-mute on");
    auto& game = match_->state().game;
    const uint8_t local = game.local_player_index;
    uint8_t other = OA_PLAYER_COUNT;
    for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index)
        if (index != local && game.players[index].in_use != 0) {
            other = index;
            break;
        }
    require(other != OA_PLAYER_COUNT, "the skirmish has no other player");
    const auto name_of = [&](uint8_t index) {
        const auto& player = game.players[index];
        return std::string(player.name, strnlen(player.name, sizeof player.name));
    };
    const std::string name = name_of(other);
    require(!name.empty() && name != name_of(local), "the players' names do not tell them apart");

    // The skirmish is taken as a match shared with other machines, which are
    // told the chat lines kept here.
    std::vector<std::string> sent;
    const ExtensionGuard guard(extension_);
    extension_ = {};
    extension_.context = &sent;
    extension_.state = [](void*, const Runtime&) -> uint32_t {
        return extension_state::multiplayer | extension_state::shared_match;
    };
    extension_.message_hooks = [](void*, Runtime&, messages::Hooks& hooks) {
        hooks.share_chat = [](void* context, const char* line) {
            const auto& runtime = *static_cast<Runtime*>(context);
            static_cast<std::vector<std::string>*>(runtime.extension_.context)->emplace_back(line);
        };
    };
    game.chat_mode = OA_CHAT_MODE_EVERYONE;

    bool running = true;
    const auto press_return = [&] {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = SDLK_RETURN;
        event.key.scancode = SDL_SCANCODE_RETURN;
        handle_sdl_event(event, running);
        event.type = SDL_EVENT_KEY_UP;
        handle_sdl_event(event, running);
    };
    // Types a line where the keyboard is, opening the chat line first when
    // nothing is being typed, and sends it.
    const auto type_line = [&](const std::string& line) {
        if (!chat_composing_)
            press_return();
        require(chat_composing_, "no line opened to type \"" + line + "\" in");
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.text = line.c_str();
        handle_sdl_event(event, running);
        require(chat_buffer_ == line, "the line typed reads \"" + chat_buffer_ + '"');
        press_return();
    };
    const auto last_line = [this] {
        const auto lines = match_message_lines();
        return lines.empty() ? std::string() : lines.back();
    };
    const auto logged = [this](std::string_view text) {
        const auto lines = match_message_lines();
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) {
            return line.find(text) != std::string::npos;
        });
    };
    // A chat line of the other player's, as one from another machine arrives.
    const auto* console = match_console();
    const auto* host = console != nullptr ? console->host : nullptr;
    require(host != nullptr && host->post_message != nullptr, "the match has no console");
    const auto other_says = [&](const std::string& words) {
        const std::string line = "<" + name + "> " + words;
        host->post_message(host->context, line.c_str(), messages::kind_player_chat, other);
    };

    // Before any mute both players' lines show, and the local one is sent.
    type_line("good morning");
    require(sent.size() == 1 && sent.back().ends_with("good morning"), "a chat line was not sent");
    require(last_line().ends_with("good morning"), "a chat line was not shown");
    other_says("first words");
    require(last_line().ends_with("first words"), "the other player's chat was not shown");

    type_line(".mute " + name);
    require(sent.size() == 1, "the .mute line was sent as chat: \"" + sent.back() + '"');
    require(!logged(".mute"), "the .mute line was shown as chat");
    const std::string muted = "[mute] " + name + ": chat pings drawings";
    require(last_line() == muted, "the .mute line was answered \"" + last_line() + '"');
    other_says("second words");
    require(!logged("second words"), "the muted player's chat was shown");
    type_line("still talking");
    require(
        sent.size() == 2 && last_line().ends_with("still talking"),
        "the local player's own chat did not go out after the mute"
    );

    // The silent player's window says a line as it is typed, but no mute line.
    show_silent_player(other, kSilentSeconds);
    require(silent_player_shown() && chat_composing_, "the silent player's window did not open");
    type_line("still there?");
    require(
        sent.size() == 3 && last_line().ends_with("still there?"),
        "the silent player's window did not say a chat line"
    );
    type_line(".unmute " + name);
    require(sent.size() == 3, "the window said the .unmute line: \"" + sent.back() + '"');
    require(!logged(".unmute"), "the window showed the .unmute line as chat");
    const std::string unmuted = "[mute] " + name + ": nothing muted";
    require(last_line() == unmuted, "the .unmute line was answered \"" + last_line() + '"');
    require(
        silent_player_shown() && chat_composing_ && chat_buffer_.empty(),
        "the window does not type on after the .unmute line"
    );
    other_says("third words");
    require(last_line().ends_with("third words"), "the player's chat did not show again");
    close_silent_player();
    std::cout << "player mute check: .mute and .unmute are answered here and not sent, from the "
                 "chat line and from the silent player's window, and the muted player's chat is "
                 "left out until it is unmuted\n";
}

} // namespace oa::app
