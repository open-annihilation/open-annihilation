// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation's run keeps of a new release (Runtime::UpdateState):
// what every game keeps (UpdateRecord), the way both games take with it
// (UpdateFlow), this runtime as the game that way stands in, and the report of
// a check.
#pragma once

#include "update_flow.hpp"

#include "oa/app/runtime.hpp"
#include "oa/app/update/ping.hpp"

#include <cstdint>
#include <memory>

namespace oa::app {

struct Runtime::UpdateState : UpdateRecord {
    class Game;

    /// The worker that reports a check to the address its feed names. Empty
    /// until a check is first reported.
    std::unique_ptr<update::Pinger> pinger;
    /// The report's generation already logged.
    uint64_t seen_ping_generation = 0;
    /// The runtime, as the flow sees it. Null until the flow is first asked for.
    std::unique_ptr<UpdateGame> game;
    /// The question, the download, the update centre and the install.
    UpdateFlow flow{*this};
};

} // namespace oa::app
