// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms options, the performance-counter clock, and the log lines that
// stand in for the error log, the assert and memory windows, and the debug
// helper.

#include "oa/kingdoms/platform/clock.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/platform/reports.hpp"

#include "oa/test/check.hpp"

#include <cmath>
#include <cstdint>

namespace {

void check_language_and_options() {
    OA_CHECK(oa::kingdoms::platform::language_name("") == "english");
    OA_CHECK(oa::kingdoms::platform::language_name("german") == "german");

    oa::kingdoms::platform::Options options;
    OA_CHECK(options.language() == oa::kingdoms::platform::default_language);
    options.set_text("InterfaceOptions", "Language", "");
    OA_CHECK(options.language() == "english");
    options.set_text("InterfaceOptions", "Language", "spanish");
    OA_CHECK(options.language() == "spanish");

    OA_CHECK(
        options.flag(
            "RendererOptions", "UseHardwareCursor", oa::kingdoms::platform::default_hardware_cursor
        ) == false
    );
    options.set_flag("RendererOptions", "UseHardwareCursor", true);
    OA_CHECK(options.flag("RendererOptions", "UseHardwareCursor", false));

    OA_CHECK(
        options.clamped_dword(
            "VisualOptions",
            "UnitRedrawPct",
            oa::kingdoms::platform::unit_redraw_minimum,
            oa::kingdoms::platform::unit_redraw_maximum,
            40
        ) == 40
    );
    options.set_dword("VisualOptions", "UnitRedrawPct", 400);
    OA_CHECK(
        options.clamped_dword(
            "VisualOptions",
            "UnitRedrawPct",
            oa::kingdoms::platform::unit_redraw_minimum,
            oa::kingdoms::platform::unit_redraw_maximum,
            40
        ) == oa::kingdoms::platform::unit_redraw_maximum
    );
    options.set_dword("VisualOptions", "UnitScale", 0);
    OA_CHECK(
        options.clamped_dword(
            "VisualOptions",
            "UnitScale",
            oa::kingdoms::platform::model_scale_minimum,
            oa::kingdoms::platform::model_scale_maximum,
            2
        ) == 0
    );
    OA_CHECK(oa::kingdoms::platform::clamped_option(7u, 0, 3, 1) == 3);
    OA_CHECK(oa::kingdoms::platform::clamped_option(std::nullopt, 0, 3, 1) == 1);
    options.set_dword("VisualOptions", "UnitScale", 0xffffffffu);
    OA_CHECK(
        options.clamped_dword(
            "VisualOptions",
            "UnitScale",
            static_cast<uint32_t>(oa::kingdoms::platform::model_scale_minimum),
            static_cast<uint32_t>(oa::kingdoms::platform::model_scale_maximum),
            2
        ) == 0
    );
    options.set_dword("RendererOptions", "UseHardwareCursor", 0xffffffffu);
    OA_CHECK(options.flag("RendererOptions", "UseHardwareCursor", true) == false);
    options.set_text("GameOptions", "RandomStartLocations", "not-a-dword");
    OA_CHECK(options.flag("GameOptions", "RandomStartLocations", true));

    const oa::kingdoms::platform::OptionSpec* side = nullptr;
    const oa::kingdoms::platform::OptionSpec* timeout = nullptr;
    const oa::kingdoms::platform::OptionSpec* favorites = nullptr;
    const oa::kingdoms::platform::OptionSpec* width = nullptr;
    const oa::kingdoms::platform::OptionSpec* damage = nullptr;
    int flags = 0;
    for (const auto& rule : oa::kingdoms::platform::option_rules) {
        if (rule.kind == oa::kingdoms::platform::OptionKind::flag)
            ++flags;
        if (rule.name == "Side")
            side = &rule;
        if (rule.name == "MultiTimeOutSecs")
            timeout = &rule;
        if (rule.name == "FavoriteUnitsPerPlayer")
            favorites = &rule;
        if (rule.name == "InGameScreenWidth")
            width = &rule;
        if (rule.name == "DisplayDamageBars")
            damage = &rule;
    }
    OA_CHECK(flags == 16);
    OA_CHECK(side != nullptr && timeout != nullptr && favorites != nullptr);
    OA_CHECK(width != nullptr && damage != nullptr);
    options.set_dword("GameOptions", "Side", 4);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *side, 1) == 7);
    options.set_dword("GameOptions", "Side", 2);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *side, 1) == 2);
    options.set_dword("GameOptions", "Side", 0xffffffffu);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *side, 1) == 0);
    options.set_text("GameOptions", "Side", "");
    OA_CHECK(oa::kingdoms::platform::option_value(options, *side, 5) == 7);
    options.set_dword("GameOptions", "MultiTimeOutSecs", 10);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *timeout, 40) == 30);
    options.set_dword("GameOptions", "MultiTimeOutSecs", 200);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *timeout, 40) == 150);
    options.set_dword("GameOptions", "FavoriteUnitsPerPlayer", 10);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *favorites, 40) == 20);
    options.set_dword("VisualOptions", "InGameScreenWidth", 8000);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *width, 640) == 8000);
    options.set_dword("VisualOptions", "DisplayDamageBars", 0xffffffffu);
    OA_CHECK(oa::kingdoms::platform::option_value(options, *damage, 1) == 0);

    const auto saved = options.preference_entries();
    oa::kingdoms::platform::Options restored;
    restored.restore(saved);
    OA_CHECK(restored.language() == "spanish");
    OA_CHECK(restored.dword("VisualOptions", "UnitRedrawPct", 0) == 400);
}

void check_clock() {
    oa::kingdoms::platform::ClockReading reading;
    reading.counter_present = true;
    reading.counter = 5000000000ull;
    reading.frequency = 1000000000ull;
    OA_CHECK(std::fabs(oa::kingdoms::platform::seconds(reading) - 5.0) < 1e-9);

    reading.counter_present = false;
    reading.file_time = 10000000ull;
    OA_CHECK(std::fabs(oa::kingdoms::platform::seconds(reading) - 1.0) < 1e-9);

    const auto host = oa::kingdoms::platform::host_clock();
    OA_CHECK(host.counter_present);
    OA_CHECK(host.frequency == 1000000000ull);
    OA_CHECK(oa::kingdoms::platform::seconds(host) >= 0.0);
}

void check_reports() {
    const auto error = oa::kingdoms::platform::record(
        oa::kingdoms::platform::ReportKind::error_log, "could not open the file"
    );
    OA_CHECK(error.kind == oa::kingdoms::platform::ReportKind::error_log);
    OA_CHECK(error.line.find("could not open the file") != std::string::npos);

    const auto assertion =
        oa::kingdoms::platform::record(oa::kingdoms::platform::ReportKind::assertion, "count");
    OA_CHECK(assertion.line.find("assert") != std::string::npos);

    const auto helper =
        oa::kingdoms::platform::record(oa::kingdoms::platform::ReportKind::debug_helper, "");
    OA_CHECK(helper.line.find("not loaded") != std::string::npos);
    OA_CHECK(helper.line.find("crash report") != std::string::npos);

    oa::platform::MemorySample sample;
    sample.working_set = 1000;
    sample.mapped = 2000;
    const auto memory = oa::kingdoms::platform::memory_report(sample);
    OA_CHECK(memory.kind == oa::kingdoms::platform::ReportKind::memory);
    OA_CHECK(memory.line.find("1000") != std::string::npos);
    OA_CHECK(memory.line.find("2000") != std::string::npos);

    const auto performance = oa::kingdoms::platform::performance_report(1.5);
    OA_CHECK(performance.kind == oa::kingdoms::platform::ReportKind::performance);
    OA_CHECK(performance.line.find("1.5") != std::string::npos);
}

} // namespace

int main() {
    check_language_and_options();
    check_clock();
    check_reports();
    return oa::test::check_exit_status();
}
