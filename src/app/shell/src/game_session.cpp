// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One game at a time. The running flag is process-wide, so a second session
// cannot start while the first is up, including while its shutdown hook runs.
#include "oa/app/shell/game_hooks.hpp"

#include <stdexcept>

namespace oa::app {

namespace {

/// The process-wide flag: true from the moment a start is accepted until
/// that game's shutdown hook has returned.
///
/// @return the flag
bool& game_is_running() {
    static bool running = false;
    return running;
}

} // namespace

bool GameSession::active() noexcept {
    return game_is_running();
}

GameSession::~GameSession() {
    try {
        shutdown_once();
    } catch (...) {
        // A destructor does not throw. drive() lets a shutdown error out.
    }
}

bool GameSession::start(const GameHooks& hooks) {
    if (game_is_running())
        throw std::runtime_error("a game is already running");
    hooks_ = hooks;
    game_is_running() = true;
    running_ = true;
    bool created = false;
    try {
        created = hooks_.create != nullptr && hooks_.create(hooks_.context);
    } catch (...) {
        running_ = false;
        game_is_running() = false;
        throw;
    }
    if (!created) {
        running_ = false;
        game_is_running() = false;
        return false;
    }
    return true;
}

void GameSession::drive() {
    if (!running_)
        return;
    while (running_) {
        if (hooks_.receive_input == nullptr || !hooks_.receive_input(hooks_.context))
            break;
        if (hooks_.step == nullptr || !hooks_.step(hooks_.context))
            break;
        if (hooks_.produce_frame != nullptr)
            hooks_.produce_frame(hooks_.context);
    }
    shutdown_once();
}

void GameSession::shutdown_once() {
    if (!running_)
        return;
    // Cleared before the hook, so a shutdown that re-enters this session
    // does not call the hook again. The process flag stays set until the
    // hook returns, so a start from inside the hook is still refused.
    running_ = false;

    struct ClearRunning {
        ~ClearRunning() { game_is_running() = false; }
    } clear;

    if (hooks_.shutdown != nullptr)
        hooks_.shutdown(hooks_.context);
}

} // namespace oa::app
