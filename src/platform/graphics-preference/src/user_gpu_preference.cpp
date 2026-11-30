// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The text of a program's graphics card value with a choice applied to it,
// on every system so that it is tested everywhere; and, outside Windows,
// the write that has nothing to write to. Windows' own is in
// user_gpu_preference_windows.cpp.
#include "oa/platform/graphics_preference/user_gpu_preference.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace oa::platform::user_gpu_preference {
namespace {

/// Tells whether a field is the GpuPreference field, in any letter case.
///
/// @param field the field, without its semicolon
/// @return true when its name, before any equals sign, is GpuPreference
bool preference_field(std::string_view field) {
    const std::string_view name = field.substr(0, field.find('='));
    return std::equal(
        name.begin(), name.end(), field_name.begin(), field_name.end(), [](char left, char right) {
            return std::tolower(static_cast<unsigned char>(left)) ==
                   std::tolower(static_cast<unsigned char>(right));
        }
    );
}

/// Returns the GpuPreference field of a choice.
///
/// @param choice power saving or high performance
/// @return the field, without its semicolon
std::string choice_field(Choice choice) {
    return std::string(field_name) + (choice == Choice::power_saving ? "=1" : "=2");
}

} // namespace

std::string apply_choice(std::string_view existing, Choice choice) {
    std::vector<std::string> fields;
    bool placed = false;
    for (std::size_t start = 0; start < existing.size();) {
        const std::size_t end = std::min(existing.find(';', start), existing.size());
        const std::string_view field = existing.substr(start, end - start);
        start = end + 1;
        if (field.empty())
            continue;
        if (!preference_field(field)) {
            fields.emplace_back(field);
            continue;
        }
        // The choice takes the first GpuPreference field's place; any
        // further one goes.
        if (choice != Choice::system && !placed)
            fields.push_back(choice_field(choice));
        placed = true;
    }
    if (choice != Choice::system && !placed)
        fields.push_back(choice_field(choice));
    std::string text;
    for (const std::string& field : fields)
        text += field + ';';
    return text;
}

#if !defined(_WIN32)
Outcome write_choice(Choice, std::string&) {
    return Outcome::unsupported;
}
#endif

} // namespace oa::platform::user_gpu_preference
