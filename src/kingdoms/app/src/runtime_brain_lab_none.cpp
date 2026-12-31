// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab in a build without the platform layer, which has no window to
// open it in.

#include "runtime_brain_lab.hpp"

namespace oa::kingdoms::app::runtime_calls {

bool brain_lab_running(const Runtime&) {
    return false;
}

void advance_brain_lab(Runtime&) {
}

bool open_brain_lab(Runtime&, std::string_view) {
    return false;
}

void forget_brain_lab(Runtime&) {
}

void restart_brain_lab(Runtime&) {
}

bool take_brain_lab_action(Runtime&, std::string_view) {
    return false;
}

bool brain_lab_setup_open(const Runtime&) {
    return false;
}

std::string brain_lab_map(const Runtime&) {
    return {};
}

void choose_brain_lab_map(Runtime&, const std::string&) {
}

uint16_t brain_lab_inspected(const Runtime&) {
    return 0;
}

} // namespace oa::kingdoms::app::runtime_calls
