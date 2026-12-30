// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The version shown at the menu and in network messages.
#pragma once

#include <string_view>

namespace oa::kingdoms::ui::frontend {

/// Menu caption including the version prefix.
inline constexpr std::string_view version_caption = "v4.0BB";

/// Network notices supply their own prefix.
inline constexpr auto version_number = version_caption.substr(1);

} // namespace oa::kingdoms::ui::frontend
