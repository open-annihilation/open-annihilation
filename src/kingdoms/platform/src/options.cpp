// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/platform/options.hpp"

#include <charconv>

namespace oa::kingdoms::platform {
namespace {

bool same_name(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        auto a = static_cast<unsigned char>(left[index]);
        auto b = static_cast<unsigned char>(right[index]);
        if (a >= 'A' && a <= 'Z')
            a = static_cast<unsigned char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<unsigned char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return true;
}

} // namespace

std::string language_name(std::string_view stored) {
    if (stored.empty() || stored.size() >= language_limit)
        return std::string(default_language);
    return std::string(stored);
}

uint32_t clamped_option(
    std::optional<uint32_t> stored, uint32_t low, uint32_t high, uint32_t fallback
) noexcept {
    if (!stored)
        return fallback;
    auto value = static_cast<int32_t>(*stored);
    const auto least = static_cast<int32_t>(low);
    const auto greatest = static_cast<int32_t>(high);
    if (value < least)
        value = least;
    if (greatest < value)
        return static_cast<uint32_t>(greatest);
    return static_cast<uint32_t>(value);
}

std::string Options::key_of(std::string_view section, std::string_view name) {
    if (section.empty())
        return std::string(name);
    std::string key;
    key.reserve(section.size() + 1 + name.size());
    key.append(section);
    key.push_back('\\');
    key.append(name);
    return key;
}

const std::string* Options::find_value(std::string_view key) const {
    for (const auto& entry : values_) {
        if (same_name(entry.first, key))
            return &entry.second;
    }
    return nullptr;
}

std::string* Options::find_value(std::string_view key) {
    for (auto& entry : values_) {
        if (same_name(entry.first, key))
            return &entry.second;
    }
    return nullptr;
}

void Options::set_text(std::string_view section, std::string_view name, std::string value) {
    const auto key = key_of(section, name);
    if (auto* existing = find_value(key)) {
        *existing = std::move(value);
        return;
    }
    values_.emplace(key, std::move(value));
}

std::optional<std::string> Options::text(std::string_view section, std::string_view name) const {
    const auto* found = find_value(key_of(section, name));
    if (found == nullptr)
        return std::nullopt;
    return *found;
}

void Options::set_dword(std::string_view section, std::string_view name, uint32_t value) {
    set_text(section, name, std::to_string(value));
}

std::optional<uint32_t>
Options::stored_dword(std::string_view section, std::string_view name) const {
    const auto* found = find_value(key_of(section, name));
    if (found == nullptr)
        return std::nullopt;
    uint32_t value = 0;
    const auto& text = *found;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        return std::nullopt;
    return value;
}

uint32_t Options::dword(std::string_view section, std::string_view name, uint32_t fallback) const {
    const auto stored = stored_dword(section, name);
    return stored ? *stored : fallback;
}

uint32_t Options::clamped_dword(
    std::string_view section, std::string_view name, uint32_t low, uint32_t high, uint32_t fallback
) const {
    return clamped_option(stored_dword(section, name), low, high, fallback);
}

void Options::set_flag(std::string_view section, std::string_view name, bool value) {
    set_dword(section, name, value ? 1u : 0u);
}

bool Options::flag(std::string_view section, std::string_view name, bool fallback) const {
    const auto stored = stored_dword(section, name);
    if (!stored)
        return fallback;
    return clamped_option(*stored, 0, 1, fallback ? 1u : 0u) != 0;
}

int32_t option_value(const Options& options, const OptionSpec& spec, int32_t fallback) {
    const int32_t missing = spec.stated_fallback ? spec.fallback : fallback;
    const auto stored = options.stored_dword(spec.section, spec.name);
    if (spec.kind == OptionKind::flag) {
        if (!stored)
            return missing != 0 ? 1 : 0;
        return clamped_option(*stored, 0, 1, 0) != 0 ? 1 : 0;
    }
    if (spec.kind == OptionKind::exact)
        return stored ? static_cast<int32_t>(*stored) : missing;

    int32_t value = missing;
    if (stored) {
        value = static_cast<int32_t>(clamped_option(
            *stored, static_cast<uint32_t>(spec.low), static_cast<uint32_t>(spec.high), 0
        ));
    }
    if (spec.kind == OptionKind::side && value > 3)
        value = 7;
    return value;
}

std::string Options::language() const {
    for (const auto& spec : text_rules) {
        if (spec.section == "InterfaceOptions" && spec.name == "Language")
            return text_value(*this, spec, default_language);
    }
    return std::string(default_language);
}

std::string
text_value(const Options& options, const TextOptionSpec& spec, std::string_view fallback) {
    const auto stored = options.text(spec.section, spec.name);
    const bool missing = !stored || stored->size() >= spec.capacity;
    if (missing || stored->empty()) {
        if (spec.empty_is_default)
            return std::string(spec.empty_text);
        if (missing)
            return std::string(fallback);
        return std::string();
    }
    return *stored;
}

int32_t mission_script_dword(const Options& options, std::string_view name, int32_t fallback) {
    const OptionSpec spec{mission_script_section, name, OptionKind::exact};
    return option_value(options, spec, fallback);
}

std::map<std::string, std::string> Options::preference_entries() const {
    return values_;
}

void Options::restore(const std::map<std::string, std::string>& entries) {
    values_ = entries;
}

} // namespace oa::kingdoms::platform
