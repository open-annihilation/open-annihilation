// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu at which to offer a missing language, and the catalogue
// and queue its notice follows.

#include "oa_layer.hpp"
#include "user_folder_state.hpp"

#include "oa/app/command_line.hpp"
#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/shell/unattended.hpp"
#include "oa/app/runtime.hpp"
#include "language_state.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/app_modes.hpp"
#include "oa/ui/oa_layer/language_notice.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace notices = oa::ui::oa_layer;
namespace frontend_state = oa::ui::frontend_state;

/// Frames in a row the main menu shows before the notice.
constexpr uint32_t kNoticeMenuFrames = 2;

/// Tells whether the environment is one nobody watches.
bool unwatched_run() {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver == nullptr)
        driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    const char* ci = SDL_getenv("CI");
    return unattended_environment(
        ci == nullptr ? std::string_view{} : std::string_view(ci),
        driver == nullptr ? std::string_view{} : std::string_view(driver)
    );
}

} // namespace

void Runtime::tell_missing_language() {
    auto* screen = notices::language_notice_screen(oa_layer_.get());
    if (first_run_blocks_language_notice() || command_line::launch_language(options_.launch)) {
        if (screen)
            oa_layer().close(screen);
        return;
    }
    if (screen) {
        if (screen->tick() == LayerAnswer::close)
            oa_layer().close(screen);
        return;
    }
    auto& run = language_notice_run_;
    if (run.closed_for_run)
        return;
    const auto wanted = notices::missing_language(preference_values_, language_state().choice);
    if (!wanted || screen_ != Screen::main_menu || frame_owned_by_package() ||
        state_.state != frontend_state::state_id::main_menu ||
        state_.pending_signal == frontend_state::signal_id::multiplayer) {
        run.main_menu_frames = 0;
        return;
    }
    if (++run.main_menu_frames < kNoticeMenuFrames ||
        oa::ui::frontend_dialogs::dialog_count() != 0 || engine_settings_dialog() != nullptr ||
        engine_settings_fonts() == nullptr)
        return;
    if ((options_.unattended || unwatched_run()) && !user_folder_state().check_shows_notice)
        return;

    notices::LanguageNoticeHost host;
    host.offer = [this, tag = wanted->tag] {
        for (const auto& pack : language_state().available)
            if (oa::ui::engine_settings::language_notice_same_tag(pack.entry.tag, tag))
                return content::OfferedLanguage{
                    .registry = pack.registry, .tag = pack.entry.tag, .bytes = pack.bytes
                };
        return content::OfferedLanguage{};
    };
    host.catalogues = [this] { return content_ ? content_service().snapshot() : nullptr; };
    host.queue = [this] {
        return content_ ? content_downloads().view() : std::vector<content::DownloadView>{};
    };
    host.draws = [this](std::string_view text) { return modern_fonts_draw(text); };
    host.download = [this](const content::OfferedLanguage& pack) {
        std::string failure;
        return download_language(pack.tag, failure);
    };
    host.use_english = [this] { set_language_choice("en"); };
    host.dismiss = [this] { language_notice_run_.closed_for_run = true; };
    notices::show_language_notice(oa_layer(), Screen::main_menu, *wanted, std::move(host));
}

} // namespace oa::app
