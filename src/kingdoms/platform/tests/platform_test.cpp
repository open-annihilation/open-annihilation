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
#include <string>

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
    OA_CHECK(flags == 26);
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

struct DwordExpect {
    const char* section{};
    const char* name{};
    oa::kingdoms::platform::OptionKind kind{};
    int32_t low{};
    int32_t high{};
    bool stated{};
    int32_t fallback{};
};

int32_t missing_dword(const DwordExpect& expect) {
    const int32_t value = expect.stated ? expect.fallback : 4;
    if (expect.kind == oa::kingdoms::platform::OptionKind::flag)
        return value != 0 ? 1 : 0;
    if (expect.kind == oa::kingdoms::platform::OptionKind::side && value > 3)
        return 7;
    return value;
}

int32_t kept_end(oa::kingdoms::platform::OptionKind kind, int32_t bound) {
    if (kind == oa::kingdoms::platform::OptionKind::side && bound > 3)
        return 7;
    if (kind == oa::kingdoms::platform::OptionKind::flag)
        return bound != 0 ? 1 : 0;
    return bound;
}

std::string lower_copy(const char* text) {
    std::string out(text);
    for (char& letter : out) {
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    }
    return out;
}

void check_dword_option(const DwordExpect& expect) {
    using oa::kingdoms::platform::OptionKind;
    const oa::kingdoms::platform::OptionSpec* rule = nullptr;
    for (const auto& candidate : oa::kingdoms::platform::option_rules) {
        if (candidate.section == expect.section && candidate.name == expect.name) {
            OA_CHECK(rule == nullptr);
            rule = &candidate;
        }
    }
    OA_CHECK(rule != nullptr);
    if (rule == nullptr)
        return;
    OA_CHECK(rule->kind == expect.kind);
    OA_CHECK(rule->low == expect.low);
    OA_CHECK(rule->high == expect.high);
    OA_CHECK(rule->stated_fallback == expect.stated);
    if (expect.stated)
        OA_CHECK(rule->fallback == expect.fallback);

    const int32_t missing = missing_dword(expect);
    oa::kingdoms::platform::Options absent;
    OA_CHECK(oa::kingdoms::platform::option_value(absent, *rule, 4) == missing);

    const auto play = [&](uint32_t bits) {
        oa::kingdoms::platform::Options options;
        options.set_dword(lower_copy(expect.section), lower_copy(expect.name), bits);
        return oa::kingdoms::platform::option_value(options, *rule, 4);
    };
    if (expect.kind == OptionKind::exact) {
        OA_CHECK(play(0) == 0);
        OA_CHECK(play(1) == 1);
        OA_CHECK(play(0xffffffffu) == -1);
    } else {
        OA_CHECK(play(static_cast<uint32_t>(expect.low - 1)) == kept_end(expect.kind, expect.low));
        OA_CHECK(play(static_cast<uint32_t>(expect.low)) == kept_end(expect.kind, expect.low));
        OA_CHECK(play(static_cast<uint32_t>(expect.high)) == kept_end(expect.kind, expect.high));
        OA_CHECK(
            play(static_cast<uint32_t>(expect.high + 1)) == kept_end(expect.kind, expect.high)
        );
        if (expect.kind == OptionKind::side) {
            OA_CHECK(play(3) == 3);
            OA_CHECK(play(4) == 7);
        }
    }

    oa::kingdoms::platform::Options wrong;
    wrong.set_text(expect.section, expect.name, "not-a-dword");
    OA_CHECK(oa::kingdoms::platform::option_value(wrong, *rule, 4) == missing);
    wrong.set_text(expect.section, expect.name, std::string(80, '9'));
    OA_CHECK(oa::kingdoms::platform::option_value(wrong, *rule, 4) == missing);
}

void check_text_option(
    const char* section,
    const char* name,
    uint32_t capacity,
    bool empty_default,
    const char* instead
) {
    const oa::kingdoms::platform::TextOptionSpec* spec = nullptr;
    for (const auto& candidate : oa::kingdoms::platform::text_rules) {
        if (candidate.section == section && candidate.name == name) {
            OA_CHECK(spec == nullptr);
            spec = &candidate;
        }
    }
    OA_CHECK(spec != nullptr);
    if (spec == nullptr)
        return;
    OA_CHECK(spec->capacity == capacity);
    OA_CHECK(spec->empty_is_default == empty_default);

    const std::string guest = "guest";
    oa::kingdoms::platform::Options missing;
    const auto missing_text = oa::kingdoms::platform::text_value(missing, *spec, guest);
    OA_CHECK(missing_text == (empty_default ? instead : guest));

    oa::kingdoms::platform::Options empty;
    empty.set_text(section, name, "");
    const auto empty_text = oa::kingdoms::platform::text_value(empty, *spec, guest);
    OA_CHECK(empty_text == (empty_default ? instead : ""));

    const auto kept = std::string(capacity - 1, 'a');
    oa::kingdoms::platform::Options fitted;
    fitted.set_text(lower_copy(section), lower_copy(name), kept);
    OA_CHECK(oa::kingdoms::platform::text_value(fitted, *spec, guest) == kept);

    oa::kingdoms::platform::Options over;
    over.set_text(section, name, std::string(capacity, 'b'));
    const auto over_text = oa::kingdoms::platform::text_value(over, *spec, guest);
    OA_CHECK(over_text == (empty_default ? instead : guest));
    over.set_text(section, name, std::string(capacity + 8, 'c'));
    const auto longer = oa::kingdoms::platform::text_value(over, *spec, guest);
    OA_CHECK(longer == (empty_default ? instead : guest));

    oa::kingdoms::platform::Options wrong;
    wrong.set_text(section, name, "not-a-dword");
    OA_CHECK(!wrong.stored_dword(section, name));
}

void check_ranges_text_and_keys() {
    using oa::kingdoms::platform::OptionKind;
    const DwordExpect dwords[] = {
        {"GameOptions", "RandomStartLocations", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "MappingOn", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "LosOn", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "CanDropPlayer", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "AllowCheating", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "DisableMapScript", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "CrusadesBalance", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "Side", OptionKind::side, 0, 7, false, 0},
        {"GameOptions", "EnemySide", OptionKind::side, 0, 7, false, 0},
        {"GameOptions", "MonarchDeath", OptionKind::ranged, 0, 1, false, 0},
        {"GameOptions", "MultiTimeOutSecs", OptionKind::ranged, 30, 150, false, 0},
        {"GameOptions", "FavoriteUnitsPerPlayer", OptionKind::ranged, 20, 1500, false, 0},
        {"VisualOptions", "InGameScreenWidth", OptionKind::exact, 0, 0, false, 0},
        {"VisualOptions", "InGameScreenHeight", OptionKind::exact, 0, 0, false, 0},
        {"VisualOptions", "DisplayDamageBars", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "AntiAlias", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "DrawShadows", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "DoShading", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "PixelSamplingRate", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "MinimizeOnDeactivate", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "BiLinearFilter", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "ScaleAll", OptionKind::flag, 0, 1, false, 0},
        {"VisualOptions", "UnitScale", OptionKind::ranged, 0, 3, false, 0},
        {"VisualOptions", "ShadowScale", OptionKind::ranged, 0, 3, false, 0},
        {"VisualOptions", "UnitRedrawPct", OptionKind::ranged, 0, 101, false, 0},
        {"RendererOptions", "UseHardwareCursor", OptionKind::flag, 0, 1, false, 0},
        {"ConsoleOptions", "NoShake", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "AllowCreon", OptionKind::flag, 0, 1, true, 1},
        {"InterfaceOptions", "ChatLevel", OptionKind::flag, 0, 1, false, 0},
        {"InterfaceOptions", "UseLeftClickIface", OptionKind::flag, 0, 1, false, 0},
        {"InterfaceOptions", "UseDefaultAlt", OptionKind::flag, 0, 1, false, 0},
        {"InterfaceOptions", "DisplayOnScreenClock", OptionKind::flag, 0, 1, false, 0},
        {"InterfaceOptions", "TextScrollTime", OptionKind::ranged, 0, 20, false, 0},
        {"InterfaceOptions", "MaxTextLines", OptionKind::ranged, 0, 20, false, 0},
        {"InterfaceOptions", "ScrollSpeed", OptionKind::ranged, 1, 64, false, 0},
        {"InterfaceOptions", "GameSpeed", OptionKind::ranged, 0, 20, true, 10},
        {"MusicOptions", "MusicOn", OptionKind::flag, 0, 1, false, 0},
        {"MusicOptions", "MusicVolume", OptionKind::ranged, 0, 127, false, 0},
        {"SoundOptions", "SoundVolume", OptionKind::ranged, 0, 64, false, 0},
        {"SoundOptions", "SoundMode", OptionKind::flag, 0, 1, false, 0},
        {"SoundOptions", "SpeechFXOn", OptionKind::flag, 0, 1, false, 0},
        {"GameOptions", "corpseallowedfrozenbluefirereloadtime", OptionKind::flag, 0, 1, false, 0},
    };
    int rules = 0;
    for (const auto& rule : oa::kingdoms::platform::option_rules) {
        (void)rule;
        ++rules;
    }
    OA_CHECK(rules == 42);
    OA_CHECK(rules == static_cast<int>(sizeof(dwords) / sizeof(dwords[0])));
    for (const auto& expect : dwords)
        check_dword_option(expect);

    check_text_option("InterfaceOptions", "Language", 64, true, "english");
    check_text_option("GameOptions", "IPAddress", 16, false, "");
    check_text_option("GameOptions", "PlayerName", 16, false, "");
    check_text_option("GameOptions", "GameName", 16, false, "");
    check_text_option("GameOptions", "GamePassword", 16, false, "");
    check_text_option("GameOptions", "FavoriteUser", 256, false, "");
    check_text_option("GameOptions", "FavoriteCampaign", 256, false, "");
    int texts = 0;
    for (const auto& rule : oa::kingdoms::platform::text_rules) {
        (void)rule;
        ++texts;
    }
    OA_CHECK(texts == 7);

    OA_CHECK(oa::kingdoms::platform::language_name(std::string(63, 'd')) == std::string(63, 'd'));
    OA_CHECK(oa::kingdoms::platform::language_name(std::string(64, 'd')) == "english");
    oa::kingdoms::platform::Options language;
    language.set_text("InterfaceOptions", "Language", std::string(64, 'e'));
    OA_CHECK(language.language() == "english");
    language.set_text("interfaceoptions", "language", "spanish");
    OA_CHECK(language.language() == "spanish");

    oa::kingdoms::platform::Options absent;
    OA_CHECK(oa::kingdoms::platform::mission_script_dword(absent, "Reached", 3) == 3);
    absent.set_dword("Mission Scripts", "Reached", 0);
    OA_CHECK(oa::kingdoms::platform::mission_script_dword(absent, "Reached", 3) == 0);
    absent.set_dword("Mission Scripts", "Reached", 0xffffffffu);
    OA_CHECK(oa::kingdoms::platform::mission_script_dword(absent, "reached", 3) == -1);
    absent.set_text("Mission Scripts", "Reached", "not-a-dword");
    OA_CHECK(oa::kingdoms::platform::mission_script_dword(absent, "Reached", 3) == 3);
    absent.set_text("Mission Scripts", "Reached", std::string(80, '9'));
    OA_CHECK(oa::kingdoms::platform::mission_script_dword(absent, "Reached", 3) == 3);
    OA_CHECK(std::string(oa::kingdoms::platform::mission_script_section) == "Mission Scripts");

    // A Kingdoms key is section\name. The other game writes section|name, and
    // the engine's own keys are dotted, so one preferences file can hold both.
    oa::kingdoms::platform::Options kingdoms;
    kingdoms.set_dword("GameOptions", "Side", 2);
    kingdoms.set_text("InterfaceOptions", "Language", "spanish");
    auto store = kingdoms.preference_entries();
    OA_CHECK(store["GameOptions\\Side"] == "2");
    OA_CHECK(store["InterfaceOptions\\Language"] == "spanish");
    store["GameOptions|Side"] = "9";
    store["InterfaceOptions|Language"] = "german";
    store["open-annihilation.game-directory"] = "/games/ta";
    oa::kingdoms::platform::Options shared;
    shared.restore(store);
    OA_CHECK(shared.dword("GameOptions", "Side", 0) == 2);
    OA_CHECK(shared.language() == "spanish");
    const auto back = shared.preference_entries();
    OA_CHECK(back.at("GameOptions|Side") == "9");
    OA_CHECK(back.at("InterfaceOptions|Language") == "german");
    OA_CHECK(back.at("open-annihilation.game-directory") == "/games/ta");
    for (const auto& entry : kingdoms.preference_entries()) {
        OA_CHECK(entry.first.find('\\') != std::string::npos);
        OA_CHECK(entry.first.find('|') == std::string::npos);
        OA_CHECK(entry.first != "GameOptions|Side");
        OA_CHECK(entry.first != "open-annihilation.game-directory");
    }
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
    check_ranges_text_and_keys();
    check_clock();
    check_reports();
    return oa::test::check_exit_status();
}
