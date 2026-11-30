// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The text of a program's graphics card value with a choice applied: the
// GpuPreference field written where there was no value, changed in place,
// and removed with the value where it was alone; Windows' own fields kept
// in their order; a second GpuPreference field, empty fields and a missing
// last semicolon tidied; the field's name matched in any letter case. On
// systems other than Windows the write does nothing.
#include "oa/platform/graphics_preference/user_gpu_preference.hpp"

#include "oa/test/check.hpp"

#include <string>

namespace {

namespace preference = oa::platform::user_gpu_preference;
using preference::Choice;

void test_new_value() {
    OA_CHECK(preference::apply_choice("", Choice::power_saving) == "GpuPreference=1;");
    OA_CHECK(preference::apply_choice("", Choice::high_performance) == "GpuPreference=2;");
    // Automatic writes nothing where there is nothing.
    OA_CHECK(preference::apply_choice("", Choice::system).empty());
}

void test_changed_and_removed() {
    OA_CHECK(
        preference::apply_choice("GpuPreference=1;", Choice::high_performance) == "GpuPreference=2;"
    );
    OA_CHECK(
        preference::apply_choice("GpuPreference=2;", Choice::high_performance) == "GpuPreference=2;"
    );
    OA_CHECK(preference::apply_choice("GpuPreference=2;", Choice::system).empty());
    OA_CHECK(preference::apply_choice("GpuPreference=0;", Choice::system).empty());
}

void test_other_fields_kept() {
    // Windows' own fields stay, in their order, the choice where it stood.
    OA_CHECK(
        preference::apply_choice(
            "SwapEffectUpgradeEnable=1;GpuPreference=2;AutoHDREnable=1;", Choice::power_saving
        ) == "SwapEffectUpgradeEnable=1;GpuPreference=1;AutoHDREnable=1;"
    );
    OA_CHECK(
        preference::apply_choice("SwapEffectUpgradeEnable=1;", Choice::high_performance) ==
        "SwapEffectUpgradeEnable=1;GpuPreference=2;"
    );
    // Automatic takes only the choice away.
    OA_CHECK(
        preference::apply_choice("GpuPreference=1;SwapEffectUpgradeEnable=1;", Choice::system) ==
        "SwapEffectUpgradeEnable=1;"
    );
}

void test_untidy_values() {
    OA_CHECK(
        preference::apply_choice("GpuPreference=1;;gpupreference=2", Choice::high_performance) ==
        "GpuPreference=2;"
    );
    OA_CHECK(
        preference::apply_choice("VRROptimizeEnable=0", Choice::power_saving) ==
        "VRROptimizeEnable=0;GpuPreference=1;"
    );
    OA_CHECK(preference::apply_choice("GPUPREFERENCE=2;", Choice::system).empty());
    // A field whose name only begins with the choice's is another.
    OA_CHECK(
        preference::apply_choice("GpuPreferenceOld=1;", Choice::system) == "GpuPreferenceOld=1;"
    );
}

void test_write_elsewhere() {
#if !defined(_WIN32)
    std::string error;
    OA_CHECK(
        preference::write_choice(Choice::high_performance, error) ==
        preference::Outcome::unsupported
    );
    OA_CHECK(error.empty());
#endif
}

} // namespace

int main() {
    test_new_value();
    test_changed_and_removed();
    test_other_fields_kept();
    test_untidy_values();
    test_write_elsewhere();
    return oa::test::check_exit_status();
}
