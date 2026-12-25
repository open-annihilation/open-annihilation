// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's registry service and the files opened from the desktop.

#include "library_host.hpp"
#include "oa_layer.hpp"
#include "user_folder_state.hpp"

#include "oa/app/content/offers.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/registry/descriptor.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/oa_layer/registry_screen.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace registry = oa::data::registry;

/// Writes a line to standard error, which the log keeps.
///
/// @param line the line
void log_line(std::string_view line) {
    std::cerr << "open-annihilation: registries: " << line << '\n';
}

uint64_t checks_asked{};
std::string notice_text;

} // namespace

oa::ui::oa_layer::RegistryHost Runtime::registry_host() {
    return {
        oa_layer(),
        content_service(),
        [this] { finish_registry_edit({}); },
        &checks_asked,
        [this](auto id, auto url) { library_host().ask_cached_picture(id, url); },
        [this](auto id, auto url) { return library_host().cached_picture(id, url); }
    };
}

void Runtime::open_add_registry(std::optional<std::string> address) {
    oa::ui::oa_layer::open_add_registry(registry_host(), std::move(address));
}

void Runtime::open_add_mirror(std::string_view registry_id) {
    oa::ui::oa_layer::open_add_mirror(registry_host(), registry_id);
}

void Runtime::take_registry_files() {
    namespace install = oa::app::package_install;
    namespace frontend_state = oa::ui::frontend_state;
    if (!install::registry_files_waiting())
        return;
    // One at a time, on the settled main menu, with nothing taking every
    // input over it and no game running.
    if (screen_ != Screen::main_menu || match_ != nullptr || frame_owned_by_package() ||
        state_.state != frontend_state::state_id::main_menu ||
        state_.pending_signal == frontend_state::signal_id::multiplayer || saves_notice_shown() ||
        oa::ui::frontend_dialogs::dialog_count() != 0 || oa_layer().modal_shown(false))
        return;
    if (UserFolderState::unwatched(options_.unattended) && !options_.check_registries)
        return;
    const std::optional<std::filesystem::path> taken = install::take_registry_file();
    if (!taken)
        return;
    log_line("opening " + path_to_utf8(*taken));

    // The platform may bring a file the system opened into the game's own
    // storage first.
    std::filesystem::path readable = *taken;
    std::string why;
    bool brought = true;
    const PlatformHooks& hooks = platform_hooks();
    if (hooks.take_opened_file != nullptr) {
        std::string copy;
        brought = hooks.take_opened_file(hooks.context, path_to_utf8(*taken).c_str(), &copy, &why);
        if (brought && !copy.empty())
            readable = path_from_utf8(copy);
    }
    // The whole file, and no more than a descriptor may hold.
    std::optional<std::vector<uint8_t>> bytes;
    if (brought) {
        std::error_code error;
        const uintmax_t size = std::filesystem::file_size(readable, error);
        if (error) {
            why = "it cannot be read";
        } else if (size > registry::max_descriptor_bytes) {
            why = "it is larger than " + std::to_string(registry::max_descriptor_bytes / 1024) +
                  " KiB";
        } else {
            std::ifstream in(readable, std::ios::binary);
            std::vector<uint8_t> contents(static_cast<std::size_t>(size));
            if (in &&
                in.read(
                    reinterpret_cast<char*>(contents.data()), static_cast<std::streamsize>(size)
                ))
                bytes = std::move(contents);
            else
                why = "it cannot be read";
        }
    }
    if (brought && hooks.release_opened_file != nullptr && readable != *taken)
        hooks.release_opened_file(hooks.context, path_to_utf8(readable).c_str());

    oa::ui::oa_layer::open_registry_file(
        registry_host(), path_to_utf8(taken->filename()), std::move(bytes), why
    );
}

uint64_t Runtime::registry_checks_asked() const noexcept {
    return checks_asked;
}

namespace {

/// Returns the sentence the Registries tab shows when a change is refused,
/// and writes the refusal to the log. Empty when the change was kept.
///
/// @param id the registry's id
/// @param refusal what the content service answered
/// @param why the content service's own words; empty to use the refusal's
/// @return the sentence; empty when nothing was refused
std::string refused_notice(std::string_view id, registry::Refusal refusal, const std::string& why) {
    if (refusal == registry::Refusal::none)
        return {};
    log_line(
        std::string(id) + ": not changed: " + std::string(registry::refusal_text(refusal)) +
        (why.empty() ? std::string() : " (" + why + ")")
    );
    return content::registries_refusal(refusal, why);
}

} // namespace

void Runtime::finish_registry_edit(std::string notice) {
    notice_text = std::move(notice);
    if (library_)
        library_->rebuild(*this);
}

std::string Runtime::registry_edit_notice() const {
    return notice_text;
}

void Runtime::change_library_registry(std::string_view id, bool on) {
    std::string why;
    const registry::Refusal refusal = content_service().set_registry_enabled(id, on, &why);
    finish_registry_edit(refused_notice(id, refusal, why));
}

void Runtime::remove_library_registry(std::string_view id) {
    std::string why;
    const registry::Refusal refusal = content_service().remove_registry(id, &why);
    finish_registry_edit(refused_notice(id, refusal, why));
}

} // namespace oa::app
