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
    // The surrender question, in the bytes the wording tables store.
    // Only the Windows wording changes. Both the code page and UTF-8 are
    // matched, as the button labels above are.
    if (caption == "Surrender this battle and exit to Windows?")
        return "Surrender this battle and exit to the system?";
    if (caption == "Dieses Gefecht aufgeben und zur Windowsoberfläche flüchten?")
        return "Dieses Gefecht aufgeben und zur Systemoberfläche flüchten?";
    if (caption == "Dieses Gefecht aufgeben und zur Windowsoberfl\xe4"
                   "che fl\xfc"
                   "chten?")
        return "Dieses Gefecht aufgeben und zur Systemoberfl\xe4"
               "che fl\xfc"
               "chten?";
    if (caption == "Serait-ce une capitulation ? Et un retour au bureau de Windows ?")
        return "Serait-ce une capitulation ? Et un retour au syst\xe8me ?";
    if (caption == "Vuoi arrenderti e uscire a Windows?")
        return "Vuoi arrenderti e uscire al sistema?";
    if (caption == "\xbfQuieres dejar la batalla y salir a Windows?")
        return "\xbfQuieres dejar la batalla y salir al sistema?";
    if (caption == "¿Quieres dejar la batalla y salir a Windows?")
        return "¿Quieres dejar la batalla y salir al sistema?";
    return std::string(caption);
}

} // namespace oa::kingdoms::ui::text
