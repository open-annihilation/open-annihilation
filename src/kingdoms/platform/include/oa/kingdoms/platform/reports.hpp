// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Errors, failed checks, and memory and performance samples. Each one is a line
// for the engine log and the crash report. No window is opened.

#include "oa/platform/memory_status.hpp"

#include <string>
#include <string_view>

namespace oa::kingdoms::platform {

/// Which fault a report line describes.
enum class ReportKind : uint8_t {
    error_log,    ///< an error message
    assertion,    ///< a failed check
    memory,       ///< a memory sample
    performance,  ///< a performance sample
    debug_helper, ///< a debug helper was asked for; there is none
};

/// One line the engine log and the crash report record.
struct Report {
    ReportKind kind{ReportKind::error_log};
    std::string line{};
};

/// Records a fault as a log line.
///
/// `detail` is kept after a short label. An empty detail still produces a
/// line. A debug-helper report says that no helper is loaded and that the
/// crash report takes its place.
///
/// @param kind which fault
/// @param detail the text that follows the label; a path or a message
/// @return the line to log
[[nodiscard]] Report record(ReportKind kind, std::string_view detail);

} // namespace oa::kingdoms::platform
