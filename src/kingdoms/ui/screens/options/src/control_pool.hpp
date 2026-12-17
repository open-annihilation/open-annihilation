// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/ui.h"
#include <array>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::ui::screens_options {

// The desktop, dialog, settings and controls share one pool. A tab change
// reclaims everything from the previous panel together. The largest page
// has 34 controls. The extra space allows for a full screen file and names.
struct ControlPool {
    using Ref = oa_ref32;
    static constexpr size_t capacity = 2 * oa::formats::gui::limit::input_bytes;
    alignas(std::max_align_t) std::array<uint8_t, capacity> bytes{};
    Ref used{alignof(std::max_align_t)};

    /// Reserves an aligned block, clearing any data left by an earlier page.
    Ref take(size_t size) {
        constexpr auto alignment = alignof(std::max_align_t);
        const auto start = (used + alignment - 1) / alignment * alignment;
        if (size > capacity - start)
            throw std::runtime_error("Options screen too large.");
        used = static_cast<Ref>(start + size);
        std::memset(bytes.data() + start, 0, size);
        return static_cast<Ref>(start);
    }

    /// Reserves space for one control or settings record.
    template <class T>
    Ref make() {
        return take(sizeof(T));
    }

    /// Resolves a nonzero reference whose whole record is in use.
    template <class T>
    T& get(Ref address) {
        if (!address || address > used || used - address < sizeof(T))
            throw std::runtime_error("Invalid options control.");
        return *reinterpret_cast<T*>(bytes.data() + address);
    }

    /// Returns the offset of a pointer into this pool, or zero for null.
    Ref ref(const void* p) const {
        return p ? static_cast<Ref>(static_cast<const uint8_t*>(p) - bytes.data()) : 0;
    }
};

} // namespace oa::kingdoms::ui::screens_options
