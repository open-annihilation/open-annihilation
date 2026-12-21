// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The browser and recording implementations of the web link seam.
#include "oa/app/shell/web_link.hpp"

#include "oa/app/shell/unattended.hpp"
#include "oa/app/shell/web_address_opener.hpp"

#include <SDL3/SDL.h>

#include <iostream>

namespace oa::app {

std::string web_link_caption(std::string_view address) {
    for (const std::string_view scheme : {"https://", "http://"})
        if (address.starts_with(scheme)) {
            address.remove_prefix(scheme.size());
            break;
        }
    if (address.ends_with('/'))
        address.remove_suffix(1);
    return "Go to " + std::string(address);
}

WebLinkHooks browser_web_links() noexcept {
    WebLinkHooks hooks{};
    hooks.open = [](void*, const char* address) { return SDL_OpenURL(address); };
    return hooks;
}

WebLinkHooks recorded_web_links(std::vector<std::string>& requests) noexcept {
    WebLinkHooks hooks{};
    hooks.context = &requests;
    hooks.open = [](void* context, const char* address) {
        static_cast<std::vector<std::string>*>(context)->emplace_back(address);
        std::cerr << recorded_web_link_line << address << '\n' << std::flush;
        return true;
    };
    return hooks;
}

WebLinkHooks install_run_web_links(bool unwatched, std::vector<std::string>& requests) {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver == nullptr)
        driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    const char* ci = SDL_getenv("CI");
    const bool recorded =
        unwatched ||
        unattended_environment(ci != nullptr ? ci : "", driver != nullptr ? driver : "");
    const WebLinkHooks hooks = recorded ? recorded_web_links(requests) : browser_web_links();
    install_web_address_opener(WebAddressOpener{hooks.context, hooks.open});
    return hooks;
}

} // namespace oa::app
