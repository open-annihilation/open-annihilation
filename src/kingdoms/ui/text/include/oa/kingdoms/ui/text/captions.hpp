// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <string>
#include <string_view>

namespace oa::kingdoms::ui::text {

/// Shows the exit caption in the language of the menu, on every system.
/// Other labels retain the wording supplied by the game.
///
/// @param caption the menu's help text in the selected language
/// @return the caption to display
[[nodiscard]] inline std::string cross_platform_caption(std::string_view caption) {
    if (caption == "Exit to Windows")
        return "Exit to the system";
    if (caption == "Zu Windows zurückkehren")
        return "Zum System zurückkehren";
    if (caption == "Zu Windows zur\xfc"
                   "ckkehren")
        return "Zum System zur\xfc"
               "ckkehren";
    if (caption == "Revenir à Windows")
        return "Revenir au système";
    if (caption == "Revenir \xe0 Windows")
        return "Revenir au syst\xe8me";
    if (caption == "Esci a Windows")
        return "Torna al sistema";
    if (caption == "Salir a Windows")
        return "Salir al sistema";
    return std::string(caption);
}

} // namespace oa::kingdoms::ui::text
