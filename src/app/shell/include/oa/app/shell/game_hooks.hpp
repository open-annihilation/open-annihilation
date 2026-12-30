// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The table a game fills so the shell can run it, and the session that runs
// one game at a time. The shell creates the game, takes each frame's input,
// steps, produces the frame and shuts the game down. Another game starts
// only after that shutdown has returned.
#pragma once

namespace oa::app {

/// What a game provides so the shell can run it. The shell keeps a copy.
/// A null member is handled as that member's comment says.
struct GameHooks {
    void* context{}; ///< passed back to every hook

    /// Creates the game's runtime and returns true when it is ready.
    ///
    /// Null, or a false return, refuses the start. A throw also refuses it,
    /// and the shell then calls no shutdown: a create that throws leaves
    /// nothing behind.
    bool (*create)(void* context){};

    /// Takes this frame's input. False ends the run before the step. Null
    /// ends the run.
    bool (*receive_input)(void* context){};

    /// Steps the game one frame. False ends the run before the frame is
    /// produced. Null ends the run.
    bool (*step)(void* context){};

    /// Produces the frame the step prepared. Null presents nothing and does
    /// not end the run.
    void (*produce_frame)(void* context){};

    /// Shuts the game down completely, once, after the run, including when a
    /// later hook ended it.
    ///
    /// Null does nothing. Another start is allowed only after this returns.
    void (*shutdown)(void* context){};
};

/// One game running in this process.
///
/// A second start throws while a game is running, including during its
/// shutdown. After shutdown returns, another start is allowed.
class GameSession {
  public:

    GameSession() = default;

    /// Shuts the game down when a session is destroyed while it is still running.
    ~GameSession();

    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;
    GameSession(GameSession&&) = delete;
    GameSession& operator=(GameSession&&) = delete;

    /// Tells whether a game owns the session, including during its shutdown.
    ///
    /// @return true until that game's shutdown hook returns
    [[nodiscard]] static bool active() noexcept;

    /// Starts the game.
    ///
    /// Returns false when create is null or returns false. Throws
    /// std::runtime_error when a game is already running. A throw from
    /// create refuses the start and calls no shutdown.
    ///
    /// @param hooks the game's hooks
    /// @return true when the game is running
    bool start(const GameHooks& hooks);

    /// Drives receive, step and produce until receive or step ends the run,
    /// then shuts the game down.
    ///
    /// Does nothing when no game is running. A second call after the run has
    /// ended does nothing.
    void drive();

  private:

    /// Shuts the game down once. A hook that throws still clears the
    /// process-wide running flag.
    void shutdown_once();

    GameHooks hooks_{};
    bool running_{};
};

} // namespace oa::app
