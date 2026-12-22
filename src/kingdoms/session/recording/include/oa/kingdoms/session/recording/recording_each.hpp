// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The call that keeps each record's bytes alive for the caller's function.
#pragma once

#include "oa/kingdoms/session/recording.hpp"

#include <filesystem>
#include <type_traits>

namespace oa::kingdoms::session::recording {

/// Walks a file and calls `on_record` while that record's bytes stay alive.
[[nodiscard]] Read walk_recording(
    const std::filesystem::path& path, void* hook, bool (*on_record)(void*, const Record&)
);

/// Calls `walk_recording` with `fn` kept alive for every record.
template <class F>
Read each_record(const std::filesystem::path& path, F&& fn) {
    using Fn = std::remove_reference_t<F>;
    return walk_recording(path, &fn, [](void* hook, const Record& record) {
        return (*static_cast<Fn*>(hook))(record);
    });
}

} // namespace oa::kingdoms::session::recording
