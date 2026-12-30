// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's handlers.

#include "oa/kingdoms/ui/frontend/startup.hpp"

namespace oa::kingdoms::ui::frontend {

const MainMenuMethods& main_menu_methods() {
    static const MainMenuMethods methods;
    return methods;
}

} // namespace oa::kingdoms::ui::frontend
