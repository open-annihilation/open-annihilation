// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A drawing device held for one scope.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include <utility>

namespace oa::kingdoms::present::core {

/// Holds one drawing acquisition. The holder can change during a nested draw,
/// so release asks the owner for its current holder again.
template <class Hooks, class Stop>
class DrawingLock {
    using Holder = decltype(std::declval<const Hooks&>().holder(nullptr));
    const Hooks& hooks_;
    void (*leave_)(void*, Holder);
    Stop stop_;
    const char* leave_name_;

  public:

    oa_ref32 device;

    /// Uses the standard drawing services.
    DrawingLock(
        const Hooks& hooks,
        Stop stop,
        const char* holder_name = "holder",
        const char* acquire_name = "acquire",
        const char* leave_name = "leave"
    )
        : DrawingLock(
              hooks, hooks.acquire, hooks.leave, stop, holder_name, acquire_name, leave_name
          ) {}

    /// Acquires the device through the owner's holder reference or handle.
    DrawingLock(
        const Hooks& hooks,
        oa_ref32 (*acquire)(void*, Holder),
        void (*leave)(void*, Holder),
        Stop stop,
        const char* holder_name = "holder",
        const char* acquire_name = "acquire",
        const char* leave_name = "leave"
    )
        : hooks_(hooks), leave_(leave), stop_(stop), leave_name_(leave_name) {
        decltype(auto) current = require_hook(hooks_.holder, holder_name, stop)(hooks_.context);
        device = require_hook(acquire, acquire_name, stop_)(hooks_.context, current);
    }

    DrawingLock(const DrawingLock&) = delete;
    DrawingLock& operator=(const DrawingLock&) = delete;

    /// Releases one acquisition on the current holder.
    ~DrawingLock() {
        decltype(auto) current = hooks_.holder(hooks_.context);
        require_hook(leave_, leave_name_, stop_)(hooks_.context, current);
    }
};

/// Names the owner and the stop from the acquire and release services given.
template <class Hooks, class Holder, class Stop>
DrawingLock(
    const Hooks&,
    oa_ref32 (*)(void*, Holder),
    void (*)(void*, Holder),
    Stop,
    const char* = "",
    const char* = "",
    const char* = ""
) -> DrawingLock<Hooks, Stop>;

} // namespace oa::kingdoms::present::core
