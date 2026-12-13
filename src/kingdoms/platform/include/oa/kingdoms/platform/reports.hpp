// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Faults the game used to show in an error log, an assert window, a memory
// window or a performance window, and the debug helper library it tried to
// load. Each one is a line for the engine log and the crash report. No
// window is opened and the helper library is not loaded.

#include "oa/platform/memory_status.hpp"

#include <string>
#include <string_view>

namespace oa::kingdoms::platform {

/// Which fault a report line describes.
enum class ReportKind : uint8_t {
    error_log,    ///< a line that used to be appended to the error log
    assertion,    ///< a failed check that used to open an assert window
    memory,       ///< a memory sample that used to open a status window
    performance,  ///< a performance sample that used to open a status window
    debug_helper, ///< the debug helper library, which is not loaded
};

/// One line the engine log and the crash report record.
struct Report {
    ReportKind kind{ReportKind::error_log};
    std::string line{};
};

/// Records a fault as a log line.
///
/// `detail` is kept after a short label. An empty detail still produces a
/// line. A debug-helper report says the helper is not loaded and that the
/// crash report stands in for it.
///
/// @param kind which fault
/// @param detail the text that follows the label; a path or a message
/// @return the line to log
[[nodiscard]] Report record(ReportKind kind, std::string_view detail);

/// Records a memory sample for the log, in place of a memory window.
///
/// @param sample the process sample
/// @return a memory report naming the working set and the committed bytes
[[nodiscard]] Report memory_report(const oa::platform::MemorySample& sample);

/// Records a performance-counter reading for the log, in place of a performance window.
///
/// @param seconds the seconds seconds() returned
/// @return a performance report
[[nodiscard]] Report performance_report(double seconds);

} // namespace oa::kingdoms::platform
