// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Photo mode in a build without the platform layer, which has no panel to open.

#include "runtime_photo.hpp"

namespace oa::kingdoms::app {

struct PhotoMode::Parts {};

PhotoMode::PhotoMode(Runtime&) {
}

PhotoMode::~PhotoMode() = default;

bool PhotoMode::open() const {
    return false;
}

bool PhotoMode::enter() {
    return false;
}

void PhotoMode::leave() {
}

void PhotoMode::settle() {
}

std::optional<bool> PhotoMode::take(const MenuEvent&) {
    return std::nullopt;
}

void PhotoMode::begin_frame() {
}

void PhotoMode::end_frame() {
}

} // namespace oa::kingdoms::app
