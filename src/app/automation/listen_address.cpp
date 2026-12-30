// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The loopback address the endpoint listens on, read and written
// (listen_address.hpp).
#include "listen_address.hpp"

#include <charconv>
#include <cstddef>
#include <system_error>

namespace oa::app::automation {
namespace {

// The hosts a listen address may name, as written.
constexpr std::string_view kIpv4Loopback = "127.0.0.1";
constexpr std::string_view kIpv6Loopback = "[::1]";
// The most decimal digits of a port.
constexpr size_t kMaxPortDigits = 5;
constexpr uint32_t kMaxPort = 65535;

// The refusal of an address that is not this machine's loopback address.
constexpr const char* kLoopbackOnly = "automation: only a loopback address can be served";

} // namespace

std::string read_listen_address(std::string_view text, ListenAddress& address) {
    const size_t colon = text.rfind(':');
    if (colon == std::string_view::npos || colon == 0)
        return "--fark-address expects 127.0.0.1:PORT or [::1]:PORT";
    const std::string_view host = text.substr(0, colon);
    const std::string_view port_text = text.substr(colon + 1);
    LoopbackFamily family = LoopbackFamily::ipv4;
    if (host == kIpv4Loopback)
        family = LoopbackFamily::ipv4;
    else if (host == kIpv6Loopback)
        family = LoopbackFamily::ipv6;
    else
        return kLoopbackOnly;
    uint32_t port = 0;
    const auto [end, problem] =
        std::from_chars(port_text.data(), port_text.data() + port_text.size(), port);
    if (port_text.empty() || port_text.size() > kMaxPortDigits || problem != std::errc{} ||
        end != port_text.data() + port_text.size() || port > kMaxPort)
        return "--fark-address expects a port from 0 through 65535";
    address = {family, static_cast<uint16_t>(port)};
    return {};
}

std::string address_text(LoopbackFamily family, uint16_t port) {
    std::string text(family == LoopbackFamily::ipv6 ? kIpv6Loopback : kIpv4Loopback);
    text += ':';
    text += std::to_string(port);
    return text;
}

} // namespace oa::app::automation
