// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// God timing, the clear colour, menu music, key commands and the sentences
// shown before game data loads.

#include "oa/kingdoms/data/defs_misc.hpp"

#include "oa/formats/tdf.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace oa::kingdoms::data::defs_misc {
namespace {

constexpr int32_t kRandDivisor = 32768;
constexpr double kChanceScale = 10000.0;
constexpr double kSecondsPerMinute = 60.0;
constexpr int32_t kFallbackWindowSeconds = 1800;
constexpr int32_t kFallbackChanceDraw = 4;
constexpr int32_t kFallbackChanceSpan = 10;
constexpr std::size_t kCommandCap = 500;
constexpr std::size_t kTrackFieldCap = 0x100;
constexpr std::size_t kTrackNumberLimit = 31;

struct KeySchemaEntry {
    int32_t code = 0;
    const char* name = nullptr;
};

#include "key_schema.inc"

constexpr char kBuiltInGraphics[] =
    "You do not have the correct version of DirectX to play Kingdoms.  Please install DX 6.1";
constexpr char kBuiltInInstall[] = "Installation Error";
constexpr char kBuiltInDisc[] =
    "The Kingdoms game CD was not found.  Please insert it into your CD-ROM drive.";
constexpr char kBuiltInData[] = "Missing Game Data";

constexpr const char* built_in_sentence(EarlyNotice notice) {
    switch (notice) {
    case EarlyNotice::graphics_version:
        return kBuiltInGraphics;
    case EarlyNotice::install_error:
        return kBuiltInInstall;
    case EarlyNotice::disc_missing:
        return kBuiltInDisc;
    case EarlyNotice::data_missing:
        return kBuiltInData;
    }
    return kBuiltInData;
}

constexpr const char* notice_section(EarlyNotice notice) {
    switch (notice) {
    case EarlyNotice::graphics_version:
        return "EL_BAD_DX_VERSION";
    case EarlyNotice::install_error:
        return "EL_INSTALL_ERROR";
    case EarlyNotice::disc_missing:
        return "EL_NO_GAME_CD";
    case EarlyNotice::data_missing:
        return "EL_MISSING_DATA";
    }
    return "EL_MISSING_DATA";
}

int32_t divide_toward_zero(int64_t product) {
    return static_cast<int32_t>(product / kRandDivisor);
}

int32_t seconds_from_minutes(double minutes) {
    const double scaled = minutes * kSecondsPerMinute;
    if (!std::isfinite(scaled))
        return 0;
    const double truncated = std::trunc(scaled);
    // Low 32 bits of the truncated number. 2^32 is exact in double.
    constexpr double modulus = 4294967296.0;
    double wrapped = std::fmod(truncated, modulus);
    if (wrapped < 0.0)
        wrapped += modulus;
    return static_cast<int32_t>(static_cast<uint32_t>(wrapped));
}

bool parse_document(std::string_view text, oa::formats::tdf::Document* document) {
    oa::formats::tdf::document_init(document);
    oa::formats::tdf::ParseError error{};
    const bool parsed = oa::formats::tdf::parse_text(
        document, text.data(), static_cast<uint32_t>(text.size()), false, &error
    );
    if (!parsed)
        oa::formats::tdf::document_free(document);
    return parsed;
}

std::string copy_capped(const char* value, std::size_t cap) {
    if (value == nullptr || cap == 0)
        return {};
    const std::size_t length = std::strlen(value);
    const std::size_t kept = length < cap - 1 ? length : cap - 1;
    return std::string(value, kept);
}

bool take_draw(std::span<const int32_t> draws, uint32_t* used, int32_t* draw) {
    if (*used >= draws.size())
        return false;
    *draw = draws[*used];
    *used += 1;
    return true;
}

} // namespace

bool read_god_schedule(std::string_view text, GodSchedule* schedule) {
    if (schedule == nullptr)
        return false;
    if (text.empty()) {
        *schedule = {};
        return true;
    }
    oa::formats::tdf::Document document{};
    if (!parse_document(text, &document))
        return false;
    GodSchedule read{};
    const oa::formats::tdf::Block* timing = oa::formats::tdf::find_child(document.root, "TIMING");
    if (timing != nullptr) {
        const double chance = oa::formats::tdf::get_double(timing, "GameChance", -1.0);
        const double earliest = oa::formats::tdf::get_double(timing, "AppearTimeMin", -1.0);
        const double latest = oa::formats::tdf::get_double(timing, "AppearTimeMax", -1.0);
        const float chance_float = static_cast<float>(chance);
        const int32_t earliest_second = seconds_from_minutes(earliest);
        const int32_t latest_second = seconds_from_minutes(latest);
        if (chance_float >= 0.f && earliest_second >= 0 && latest_second >= 0) {
            read.window_open = true;
            read.game_chance = chance_float;
            read.earliest_second = earliest_second;
            read.latest_second = latest_second;
        }
    }
    oa::formats::tdf::document_free(&document);
    *schedule = read;
    return true;
}

bool god_appearance_second(
    const GodSchedule& schedule,
    std::span<const int32_t> draws,
    uint32_t* draws_used,
    int16_t* second
) {
    if (second == nullptr)
        return false;
    uint32_t used = 0;
    int32_t draw = 0;
    if (!take_draw(draws, &used, &draw))
        return false;
    int16_t delay = 0;
    if (schedule.window_open) {
        const int32_t rolled = divide_toward_zero(static_cast<int64_t>(draw) * 10000);
        const double threshold = static_cast<double>(schedule.game_chance) * kChanceScale;
        if (static_cast<double>(rolled) <= threshold) {
            int32_t span_draw = 0;
            if (!take_draw(draws, &used, &span_draw))
                return false;
            const int32_t width = schedule.latest_second - schedule.earliest_second;
            const int32_t offset = divide_toward_zero(static_cast<int64_t>(span_draw) * width);
            delay = static_cast<int16_t>(
                static_cast<int16_t>(offset) + static_cast<int16_t>(schedule.earliest_second)
            );
        }
    } else {
        const int32_t rolled = divide_toward_zero(static_cast<int64_t>(draw) * kFallbackChanceSpan);
        if (rolled == kFallbackChanceDraw) {
            int32_t span_draw = 0;
            if (!take_draw(draws, &used, &span_draw))
                return false;
            const int32_t offset =
                divide_toward_zero(static_cast<int64_t>(span_draw) * kFallbackWindowSeconds);
            delay = static_cast<int16_t>(
                static_cast<int16_t>(offset) + static_cast<int16_t>(kFallbackWindowSeconds)
            );
        }
    }
    if (draws_used != nullptr)
        *draws_used = used;
    *second = delay;
    return true;
}

bool read_render_settings(std::string_view text, RenderSettings* settings) {
    if (settings == nullptr)
        return false;
    if (text.empty()) {
        *settings = {};
        return true;
    }
    oa::formats::tdf::Document document{};
    if (!parse_document(text, &document))
        return false;
    RenderSettings read{};
    const oa::formats::tdf::Block* info = oa::formats::tdf::find_child(document.root, "RENDERINFO");
    if (info != nullptr) {
        read.listed = true;
        read.transparent_color = oa::formats::tdf::get_int(info, "transparentcolor", 5);
    }
    oa::formats::tdf::document_free(&document);
    *settings = read;
    return true;
}

bool read_interface_music(std::string_view text, InterfaceMusic* music) {
    if (music == nullptr)
        return false;
    if (text.empty()) {
        *music = {};
        return true;
    }
    oa::formats::tdf::Document document{};
    if (!parse_document(text, &document))
        return false;
    InterfaceMusic read{};
    const oa::formats::tdf::Block* section =
        oa::formats::tdf::find_child(document.root, "InterfaceMusic");
    if (section != nullptr) {
        read.listed = true;
        const char* value = oa::formats::tdf::find_value(section, "musictracks");
        const std::string field = copy_capped(value == nullptr ? "" : value, kTrackFieldCap);
        std::size_t index = 0;
        while (index < field.size() && read.tracks.size() < kTrackNumberLimit) {
            const char character = field[index];
            if (character == ' ' || character == ',' || character == ';' || character == '\t' ||
                character == '\n') {
                ++index;
                continue;
            }
            const std::size_t start = index;
            while (index < field.size()) {
                const char next = field[index];
                if (next == ' ' || next == ',' || next == ';' || next == '\t' || next == '\n')
                    break;
                ++index;
            }
            const std::string token = field.substr(start, index - start);
            const int32_t number = oa::formats::tdf::parse_int(token.c_str());
            read.tracks.push_back(static_cast<uint8_t>(number));
        }
    }
    oa::formats::tdf::document_free(&document);
    *music = std::move(read);
    return true;
}

bool read_key_commands(std::string_view text, KeyCommands* commands) {
    if (commands == nullptr)
        return false;
    KeyCommands read{};
    read.bindings.reserve(std::size(kKeySchema));
    const oa::formats::tdf::Block* section = nullptr;
    oa::formats::tdf::Document document{};
    const bool have_document = !text.empty();
    if (have_document) {
        if (!parse_document(text, &document))
            return false;
        section = oa::formats::tdf::find_child(document.root, "CUSTOMKEYS");
    }
    read.section_present = section != nullptr;
    for (const KeySchemaEntry& entry : kKeySchema) {
        KeyBinding binding{};
        binding.code = entry.code;
        binding.name = entry.name;
        if (section != nullptr) {
            const char* value = oa::formats::tdf::find_value(section, entry.name);
            if (value != nullptr && value[0] != '\0') {
                binding.command_set = true;
                binding.command = copy_capped(value, kCommandCap);
            }
        }
        read.bindings.push_back(std::move(binding));
    }
    if (have_document)
        oa::formats::tdf::document_free(&document);
    *commands = std::move(read);
    return true;
}

bool read_early_message(
    std::string_view text, EarlyNotice notice, std::string_view language, EarlyMessage* message
) {
    if (message == nullptr)
        return false;
    EarlyMessage read{};
    read.text = built_in_sentence(notice);
    if (!text.empty()) {
        oa::formats::tdf::Document document{};
        if (!parse_document(text, &document))
            return false;
        const oa::formats::tdf::Block* section =
            oa::formats::tdf::find_child(document.root, notice_section(notice));
        if (section != nullptr && !language.empty()) {
            std::string name(language);
            const char* value = oa::formats::tdf::find_value(section, name.c_str());
            if (value != nullptr) {
                read.from_file = true;
                read.text = value;
            }
        }
        oa::formats::tdf::document_free(&document);
    }
    *message = std::move(read);
    return true;
}

} // namespace oa::kingdoms::data::defs_misc
