// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation's run keeps of a new release (Runtime::UpdateState):
// what every game keeps (UpdateRecord), the way both games take with it
// (UpdateFlow), and this runtime as the game that way stands in.
#pragma once

#include "oa/app/update/flow.hpp"

#include "oa/app/runtime.hpp"

#include <memory>

namespace oa::app {

struct Runtime::UpdateState : UpdateRecord {
    class Game;

    /// The runtime, as the flow sees it. Null until the flow is first asked for.
    std::unique_ptr<UpdateGame> game;
    /// The question, the download, the update centre and the install.
    UpdateFlow flow{*this};
};

} // namespace oa::app
