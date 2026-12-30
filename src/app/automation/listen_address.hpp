// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The loopback address the endpoint listens on, as --fark-address gives it
// and as the endpoint's file and log write it.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::app::automation {

/// The address the endpoint listens on when --fark-address names none:
/// 127.0.0.1, at a port the system chooses.
inline constexpr std::string_view default_listen_address = "127.0.0.1:0";

/// The loopback address a listener is bound to.
enum class LoopbackFamily : uint8_t {
    ipv4, ///< 127.0.0.1
    ipv6, ///< ::1
};

/// A loopback address and port the endpoint listens on.
struct ListenAddress {
    LoopbackFamily family = LoopbackFamily::ipv4;
    uint16_t port{}; ///< 0 lets the system choose one
};

/// Reads a listen address: 127.0.0.1:PORT or [::1]:PORT, PORT from 0 to 65535.
///
/// @param text the address
/// @param[out] address the address read; unchanged on failure
/// @return an empty text when the address was read; otherwise why it was
///         refused: "automation: only a loopback address can be served" for
///         another host, or a description of the form expected
[[nodiscard]] std::string read_listen_address(std::string_view text, ListenAddress& address);

/// Writes an address as the endpoint gives it: 127.0.0.1:PORT or [::1]:PORT.
///
/// @param family the loopback address
/// @param port the port
/// @return the text
[[nodiscard]] std::string address_text(LoopbackFamily family, uint16_t port);

} // namespace oa::app::automation
