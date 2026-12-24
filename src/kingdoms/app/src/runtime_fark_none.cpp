// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The automation endpoint in a build that opens no window: there is none.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app::runtime_calls {

std::string endpoint_refusal(bool) {
    return {};
}

void open_endpoint(Runtime&) {
}

void serve_endpoint(Runtime&, oa::app::FrameStage) {
}

} // namespace oa::kingdoms::app::runtime_calls
