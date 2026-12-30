// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Looks up one host without holding the caller past a cancel or a time limit.
#pragma once

#include "oa/netgame/http/client.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace oa::netgame::http {

/// One IPv4 lookup.
struct LookupResult {
    Failure failure = Failure::none; ///< none when `ip` was written
    std::string detail;              ///< why it failed, for a log
    uint8_t ip[4]{};                 ///< the address, when the lookup worked
};

struct LookupState;
/// A pending name lookup. Drop the handle to ignore its eventual answer.
using Lookup = std::shared_ptr<LookupState>;

/// Starts the detached resolver for a host name.
/// @param host the full name, before the address field's length limit
/// @param resolver null selects the system resolver
/// @return a handle to poll without waiting
[[nodiscard]] Lookup start_lookup(std::string host, Resolver resolver);

/// @param lookup a handle returned by start_lookup
/// @param wait_ms the total allowed time since starting
/// @return the result, or no value while the resolver is still working
[[nodiscard]] std::optional<LookupResult> poll_lookup(const Lookup& lookup, uint32_t wait_ms);

/// Resolves a host to one IPv4 address.
///
/// A numeric address is read on this thread. A name runs on a detached helper
/// that keeps its own copy of the lookup; this thread waits in slices of at
/// most 50 milliseconds and returns on cancel or when `wait_ms` has passed.
/// The helper then finishes on its own.
///
/// @param host the host, as the address names it
/// @param resolver the name resolver; null uses the sockets' IPv4 resolver
/// @param cancel read between waits; null cannot cancel
/// @param wait_ms how long to wait, in milliseconds
/// @return the address, or why it is not available
[[nodiscard]] LookupResult
lookup_ipv4(std::string host, Resolver resolver, const std::atomic<bool>* cancel, uint32_t wait_ms);

} // namespace oa::netgame::http
