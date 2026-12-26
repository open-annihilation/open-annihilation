// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The platform's hooks, kept for the run (platform_hooks.hpp).
#include "oa/app/shell/platform_hooks.hpp"

#include "oa/platform/files.hpp"

namespace oa::app {
namespace {

/// Returns the hooks of the run, all null until set_platform_hooks.
///
/// @return the kept copy
PlatformHooks& installed_hooks() noexcept {
    static PlatformHooks hooks{};
    return hooks;
}

} // namespace

void set_platform_hooks(const PlatformHooks& hooks) noexcept {
    installed_hooks() = hooks;
}

const PlatformHooks& platform_hooks() noexcept {
    return installed_hooks();
}

BroughtFile bring_opened_file(const std::filesystem::path& source) {
    BroughtFile brought;
    brought.readable = source;
    const PlatformHooks& hooks = platform_hooks();
    if (hooks.take_opened_file == nullptr)
        return brought;
    std::string copy;
    brought.brought = hooks.take_opened_file(
        hooks.context, platform::path_to_utf8(source).c_str(), &copy, &brought.why
    );
    if (brought.brought && !copy.empty())
        brought.readable = platform::path_from_utf8(copy);
    return brought;
}

void release_brought_file(
    const std::filesystem::path& source, const std::filesystem::path& readable
) {
    if (readable == source)
        return;
    const PlatformHooks& hooks = platform_hooks();
    if (hooks.release_opened_file != nullptr)
        hooks.release_opened_file(hooks.context, platform::path_to_utf8(readable).c_str());
}

} // namespace oa::app
