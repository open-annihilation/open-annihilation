// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Keep the replacement allocation functions separate from the containers
// whose releases we observe. GCC 12 can otherwise inline just the allocation
// and diagnose a malloc paired with a call to operator delete.
#include "effect_releases.hpp"

#include <cstdlib>
#include <iterator>
#include <new>

using namespace effect_releases;

void* operator new(std::size_t bytes) {
    if (auto* data = std::malloc(bytes ? bytes : 1))
        return data;
    throw std::bad_alloc{};
}

void operator delete(void* data) noexcept {
    if (manager_trace && data) {
        ++manager_trace->releases;
        manager_trace->matched = data == manager_trace->expected;
    }
    std::free(data);
}

void operator delete(void* data, std::size_t) noexcept {
    ::operator delete(data);
}

void* operator new[](std::size_t bytes) {
    if (auto* data = std::malloc(bytes ? bytes : 1))
        return data;
    throw std::bad_alloc{};
}

void operator delete[](void* data) noexcept {
    if (releases && data) {
        for (size_t i = 0; i < std::size(releases->pointers); ++i) {
            if (data == releases->pointers[i]) {
                releases->released[releases->used++] = releases->ids[i];
                releases->pointers[i] = nullptr;
                break;
            }
        }
    }
    std::free(data);
}

void operator delete[](void* data, std::size_t) noexcept {
    ::operator delete[](data);
}
