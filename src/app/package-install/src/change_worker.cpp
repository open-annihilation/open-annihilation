// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A change made on a thread of its own, so that the picture goes on while a
// rename waits for files another program holds.

#include "files.hpp"

#include "oa/app/package_install/change_worker.hpp"

#include <algorithm>
#include <exception>
#include <string>
#include <tuple>
#include <utility>

namespace oa::app::package_install {

namespace {

/// The slices a wait is slept in, in milliseconds, so that stop ends it soon.
constexpr uint32_t wait_slice_ms = 20;

} // namespace

ChangeWorker::ChangeWorker(ChangeOptions options) : timing(std::move(options)) {
}

ChangeWorker::~ChangeWorker() {
    stop();
}

ChangeOptions ChangeWorker::options() {
    ChangeOptions made = timing;
    made.hooks.context = this;
    made.hooks.rename = [](void* context,
                           const std::filesystem::path& from,
                           const std::filesystem::path& to,
                           std::error_code& error) {
        const ChangeHooks& hooks = static_cast<ChangeWorker*>(context)->timing.hooks;
        if (hooks.rename != nullptr)
            hooks.rename(hooks.context, from, to, error);
        else
            rename_exclusively(from, to, error);
    };
    made.hooks.wait = [](void* context, uint32_t milliseconds) {
        auto& self = *static_cast<ChangeWorker*>(context);
        {
            const base::threads::LockGuard guard(self.mutex_);
            self.waits_ = true;
        }
        self.moved_.notify_all();
        const ChangeHooks& hooks = self.timing.hooks;
        if (hooks.wait != nullptr) {
            hooks.wait(hooks.context, milliseconds);
            return;
        }
        while (milliseconds > 0 && !self.stopping_.load()) {
            const uint32_t slice = std::min(milliseconds, wait_slice_ms);
            base::threads::sleep_ms(slice);
            milliseconds -= slice;
        }
    };
    made.hooks.stopped = [](void* context) {
        return static_cast<ChangeWorker*>(context)->stopping_.load();
    };
    return made;
}

void ChangeWorker::run(void* worker) noexcept {
    auto& self = *static_cast<ChangeWorker*>(worker);
    try {
        self.work_(self.options());
    } catch (const std::exception& failure) {
        detail::log_line(std::string("a change ended early: ") + failure.what());
    }
    {
        const base::threads::LockGuard guard(self.mutex_);
        self.ended_.store(true);
    }
    self.moved_.notify_all();
}

bool ChangeWorker::start(Work work, std::function<void()> done) {
    if (busy_)
        return false;
    work_ = std::move(work);
    done_ = std::move(done);
    waits_ = false;
    ended_.store(false);
    stopping_.store(false);
    busy_ = true;
    if (base::threads::start_thread(thread_, &ChangeWorker::run, this)) {
        const base::threads::LockGuard guard(mutex_);
        moved_.wait(mutex_, [this] { return waits_ || ended_.load(); });
    } else {
        // Without a thread the change is made here, its waits included.
        run(this);
    }
    std::ignore = pump();
    return true;
}

bool ChangeWorker::pump() {
    if (!ended())
        return false;
    base::threads::join_thread(thread_);
    // Told once it is no longer under way, so that `done` can start another.
    work_ = nullptr;
    const auto done = std::exchange(done_, nullptr);
    busy_ = false;
    if (done)
        done();
    return true;
}

void ChangeWorker::stop() noexcept {
    if (!busy_)
        return;
    stopping_.store(true);
    base::threads::join_thread(thread_);
    work_ = nullptr;
    done_ = nullptr;
    busy_ = false;
}

} // namespace oa::app::package_install
