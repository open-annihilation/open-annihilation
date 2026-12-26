// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A change to the player's packages that does not hold up the picture. On
// Windows a virus scanner or the search index often holds a new file for a
// moment, and a rename is then tried again for a while (ChangeOptions). The
// change runs on a thread of its own, so that the game goes on drawing while
// it waits. One that has nothing to wait for has ended when start returns.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/base/threads.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <system_error>

namespace oa::app::package_install {

/// Makes one change at a time, off the thread that draws once it must wait.
class ChangeWorker {
  public:

    /// Makes a change. It runs on the worker's thread, so it uses only what
    /// it was given, and passes the options on to the change.
    using Work = std::function<void(const ChangeOptions& options)>;

    /// The waits and the hooks of the next change. The hooks run on the
    /// worker's thread; `expected` is the work's to set.
    ChangeOptions timing{};

    /// Starts with no change under way.
    ///
    /// @param options the waits and the hooks
    explicit ChangeWorker(ChangeOptions options = {});

    /// Gives up a change under way (stop).
    ~ChangeWorker();

    ChangeWorker(const ChangeWorker&) = delete;
    ChangeWorker& operator=(const ChangeWorker&) = delete;

    /// Starts a change, and returns once it has ended or first waits for
    /// files another program holds. One that has ended is told before this
    /// returns; the other is told by a later pump.
    ///
    /// @param work the change
    /// @param done told on the calling thread once the change has ended
    /// @return false when another change is under way, and nothing was started
    bool start(Work work, std::function<void()> done);

    /// Tells whether a change is under way, or has ended and was not told.
    ///
    /// @return true from start until `done` is called
    [[nodiscard]] bool busy() const noexcept { return busy_; }

    /// Tells whether the change has ended and the next pump tells of it.
    ///
    /// @return true once it has ended
    [[nodiscard]] bool ended() const noexcept { return busy_ && ended_.load(); }

    /// Tells of a change that has ended.
    ///
    /// @return true when one had, and its `done` was called
    bool pump();

    /// Gives up a change under way and waits for its thread. No rename waits
    /// any longer: each still to come is tried once, and what stays half done
    /// is left for recover_changes. `done` is not called.
    void stop() noexcept;

  private:

    /// Runs the change on the worker's thread.
    ///
    /// @param worker the ChangeWorker
    static void run(void* worker) noexcept;

    /// The change's options, whose hooks pass on to `timing`'s.
    ///
    /// @return the options
    [[nodiscard]] ChangeOptions options();

    base::threads::Thread thread_{};
    base::threads::Mutex mutex_{};
    base::threads::ConditionVariable moved_{}; ///< signalled as it first waits, and as it ends
    bool waits_{};                             ///< it has waited; guarded by mutex_
    std::atomic<bool> ended_{};
    std::atomic<bool> stopping_{};
    bool busy_{};
    Work work_{};
    std::function<void()> done_{};
};

} // namespace oa::app::package_install
