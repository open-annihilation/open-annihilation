// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Files another program holds for a while, for the tests of the changes to
// the player's packages. The time is the sum of the waits asked for, and no
// wait sleeps.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/change_worker.hpp"
#include "oa/base/threads.hpp"
#include "oa/test/check.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <system_error>

namespace oa::test {

/// Refuses renames as a virus scanner that holds the files does.
class HeldFiles {
  public:

    /// Held until the test lets go.
    static constexpr uint32_t for_good = UINT32_MAX;

    /// Holds the files from now on.
    ///
    /// @param milliseconds how long, in the waits' own time
    /// @param renames how many renames pass before the files are held
    explicit HeldFiles(uint32_t milliseconds, int renames = 0)
        : until_(milliseconds), passing_(renames) {}

    HeldFiles(const HeldFiles&) = delete;
    HeldFiles& operator=(const HeldFiles&) = delete;

    /// The waits and the hooks a change is given.
    ///
    /// @return them, with the usual lengths of the waits
    [[nodiscard]] app::package_install::ChangeOptions timing() {
        app::package_install::ChangeOptions options{};
        options.hooks.context = this;
        options.hooks.rename = &HeldFiles::rename;
        options.hooks.wait = &HeldFiles::wait;
        return options;
    }

    /// Stops the time: a wait lasts until `resume`.
    void pause() noexcept { paused_.store(true); }

    /// Lets the time pass again.
    void resume() noexcept { paused_.store(false); }

    /// Holds nothing any longer.
    void let_go() noexcept { until_.store(0); }

    /// Returns how long the changes have waited, in milliseconds.
    ///
    /// @return the sum of the waits
    [[nodiscard]] uint32_t waited() const noexcept { return waited_.load(); }

  private:

    /// Renames as the default does, or refuses while the files are held.
    ///
    /// @param context the HeldFiles
    /// @param from the path renamed
    /// @param to its new path
    /// @param[out] error why it failed
    static void rename(
        void* context,
        const std::filesystem::path& from,
        const std::filesystem::path& to,
        std::error_code& error
    ) {
        auto& self = *static_cast<HeldFiles*>(context);
        if (self.passing_.load() <= 0 && self.waited_.load() < self.until_.load()) {
#ifdef _WIN32
            error = std::error_code(32, std::system_category());
#else
            error = std::make_error_code(std::errc::device_or_resource_busy);
#endif
            return;
        }
        self.passing_.fetch_sub(1);
        if (std::filesystem::is_regular_file(from, error))
            std::filesystem::rename(from, to, error);
        else
            app::package_install::rename_exclusively(from, to, error);
    }

    /// Adds a wait to the time, once that is not paused.
    ///
    /// @param context the HeldFiles
    /// @param milliseconds how long the change asks to wait
    static void wait(void* context, uint32_t milliseconds) {
        auto& self = *static_cast<HeldFiles*>(context);
        while (self.paused_.load())
            base::threads::sleep_ms(1);
        self.waited_.fetch_add(milliseconds);
    }

    std::atomic<uint32_t> until_;
    std::atomic<int> passing_;
    std::atomic<uint32_t> waited_{};
    std::atomic<bool> paused_{};
};

/// Waits until a change that is under way has ended, for a second at the most.
///
/// @param ended tells whether it has
template <typename Ended>
void wait_for_end(const Ended& ended) {
    for (int step = 0; step < 1000 && !ended(); ++step)
        base::threads::sleep_ms(1);
    OA_CHECK(ended());
}

} // namespace oa::test
