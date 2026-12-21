// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The panels of the registration consoles, from the files under gui/. The
// game installs none of them as they are shown here.
#pragma once

#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_shell::panels {

/// Returns gui/oa_by_register.gui, the web registration console.
[[nodiscard]] std::string_view web_console() noexcept;

/// Returns gui/oa_by_register_deck.gui, the web console of a machine without
/// a browser.
[[nodiscard]] std::string_view deck_console() noexcept;

/// Returns gui/byregisterconsole.gui, the in-game registration form.
[[nodiscard]] std::string_view form_console() noexcept;

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell::panels
