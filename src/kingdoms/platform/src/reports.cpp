// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/platform/reports.hpp"

namespace oa::kingdoms::platform {
namespace {

const char* label(ReportKind kind) noexcept {
    switch (kind) {
    case ReportKind::error_log:
        return "error";
    case ReportKind::assertion:
        return "assert";
    case ReportKind::memory:
        return "memory";
    case ReportKind::performance:
        return "performance";
    case ReportKind::debug_helper:
        return "debug helper";
    }
    return "error";
}

} // namespace

Report record(ReportKind kind, std::string_view detail) {
    Report report;
    report.kind = kind;
    report.line = label(kind);
    if (kind == ReportKind::debug_helper) {
        report.line += " not loaded; the crash report stands in for it";
        if (!detail.empty()) {
            report.line += ": ";
            report.line.append(detail);
        }
        return report;
    }
    if (!detail.empty()) {
        report.line += ": ";
        report.line.append(detail);
    }
    return report;
}

} // namespace oa::kingdoms::platform
