// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include <functional>
#include <string>

namespace oa::kingdoms::app::fixture {

/// Loads the installed menu faces for a room outside the menu loop.
void bind_chat_font(ui::screens_multiplayer::Session& session, AssetStore& assets);

/// Measures text and counts pictures for the War Room's lists as the menu does.
void bind_measures(ui::screens_multiplayer::Session& session, AssetStore& assets);

#if defined(__linux__)
/// Advertises a room until the guest completes its visit and checks admission.
void with_host(const std::string& address, const std::function<void()>& visit);
#endif

} // namespace oa::kingdoms::app::fixture
