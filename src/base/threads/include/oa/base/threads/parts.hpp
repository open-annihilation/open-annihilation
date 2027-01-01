// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Work cut into parts that may run at the same time, for layers that cannot
// reach the platform layer's job pool. The caller cuts its work by its data,
// never by the number of threads, and each part writes only its own output,
// so the result is the same whoever runs the parts and in whatever order.

#include "oa/base/threads.hpp"

#include <cstdint>
#include <exception>
#include <memory>
#include <type_traits>

namespace oa::base::threads {

/// Runs one part of a job; run_parts keeps what it throws from leaving it.
using PartEntry = void (*)(void* job, uint32_t part);

/// Runs a job's parts, on other threads when there are any.
struct PartsHooks {
    void* context{};
    /// Runs entry(job, part) for every part in [0, parts), in any order and
    /// at the same time, and returns once all have run. Null runs them in
    /// order on the calling thread.
    void (*run)(void* context, uint32_t parts, PartEntry entry, void* job){};
};

/// Runs part(index) for every part in [0, parts) through the hooks, or in
/// order on the calling thread without them.
///
/// An exception a part throws reaches the caller once every part has run or
/// failed: that of the lowest part when several throw, which is the one a run
/// in order would have met. Run in order, the parts after it do not run.
///
/// @param hooks who runs the parts
/// @param parts number of parts
/// @param part callable taking the part's index
template <typename Part>
void run_parts(const PartsHooks& hooks, uint32_t parts, Part&& part) {
    if (hooks.run == nullptr || parts < 2) {
        for (uint32_t index = 0; index < parts; ++index)
            part(index);
        return;
    }

    struct Job {
        std::remove_reference_t<Part>* part{};
        Mutex lock{};
        uint32_t failed_part{};
        std::exception_ptr failure{};
    };

    Job job;
    job.part = std::addressof(part);
    hooks.run(
        hooks.context,
        parts,
        [](void* context, uint32_t index) {
            auto& running = *static_cast<Job*>(context);
            try {
                (*running.part)(index);
            } catch (...) {
                const LockGuard guard(running.lock);
                if (running.failure == nullptr || index < running.failed_part) {
                    running.failed_part = index;
                    running.failure = std::current_exception();
                }
            }
        },
        &job
    );
    if (job.failure != nullptr)
        std::rethrow_exception(job.failure);
}

} // namespace oa::base::threads
