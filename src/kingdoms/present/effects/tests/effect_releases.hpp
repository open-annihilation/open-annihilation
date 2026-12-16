// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>

namespace effect_releases {
struct ReleaseTrace {
    const void* pointers[5]{};
    uint32_t ids[5]{};
    uint32_t released[5]{};
    size_t used{};
};

inline ReleaseTrace* releases{};

struct ManagerTrace {
    const void* expected{};
    uint32_t releases{};
    bool matched{};
};

inline ManagerTrace* manager_trace{};
} // namespace effect_releases
