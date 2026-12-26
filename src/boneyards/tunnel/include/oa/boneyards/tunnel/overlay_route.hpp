// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// One battle's route through the relay, built on Tunnel. The route claims
// every address in 10.66.0.0/16, names this client's overlay address as its
// own, carries datagrams and streams of bytes through the relay, and hands
// back what arrives for this client. install_overlay_route puts one such
// route on the shared socket layer (oa/netgame/socket/overlay_route.hpp),
// which both games' sessions use; remove_overlay_route takes it off.

#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/tunnel.hpp"
#include "oa/netgame/socket/overlay_route.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::boneyards::tunnel {

/// The longest a route being removed waits for the relay to take its last bytes, in milliseconds.
inline constexpr uint32_t route_finish_ms = 1000;

/// Called once when the relay cannot be reached for a route.
///
/// @param context the value install was given for this callback
using OverlayRouteNotice = void (*)(void* context);

/// One route through the relay for one battle.
///
/// A route is not copied or moved. install starts its tunnel toward the
/// relay; pump advances it without waiting and reports a relay that cannot
/// be reached through the notice, once, until the route is removed or
/// installed again.
class TunnelRoute {
  public:

    TunnelRoute() = default;

    TunnelRoute(const TunnelRoute&) = delete;
    TunnelRoute& operator=(const TunnelRoute&) = delete;

    /// Starts this route toward the relay named by the launch.
    ///
    /// A route already started is removed first. When the relay cannot be
    /// opened at all, the notice is called and no route is started.
    ///
    /// @param launch the overlay fields of this battle
    /// @param notice called once when the relay cannot be reached; may be null
    /// @param notice_context passed to notice
    /// @return false when the relay could not be opened
    bool
    install(const OverlayLaunch& launch, OverlayRouteNotice notice, void* notice_context = nullptr);

    /// Stops this route and closes its tunnel, if one is started.
    ///
    /// What the game sent last goes out first: a session that closes tells
    /// the other machines that its player left, and they wait for that
    /// player until they hear it. This waits for the relay to take it, at
    /// most route_finish_ms.
    void remove();

    /// Tells whether this route is started.
    ///
    /// @return true between a successful install and remove
    [[nodiscard]] bool installed() const noexcept { return installed_; }

    /// True for an address in 10.66.0.0/16.
    ///
    /// @param ip the address
    /// @return true when this route carries ip
    [[nodiscard]] bool claims(const uint8_t ip[4]) const;

    /// Writes this client's overlay address.
    ///
    /// @param[out] ip the address
    /// @return false when no route is started
    [[nodiscard]] bool self_address(uint8_t ip[4]) const;

    /// Carries one datagram. A datagram larger than one record is refused.
    ///
    /// @param to the destination address
    /// @param source_port the port this client sends from
    /// @param destination_port the port the datagram is for
    /// @param bytes the datagram; may be null when size is 0
    /// @param size the datagram length in bytes
    /// @return false when the datagram was not taken
    [[nodiscard]] bool send_datagram(
        const uint8_t to[4],
        uint16_t source_port,
        uint16_t destination_port,
        const uint8_t* bytes,
        std::size_t size
    );

    /// Carries a stream of bytes, split into records the relay accepts.
    ///
    /// @param to the destination address
    /// @param source_port the port this client sends from
    /// @param destination_port the port the bytes are for
    /// @param bytes the bytes; may be null when size is 0
    /// @param size the byte count
    /// @return false when the bytes were not taken
    [[nodiscard]] bool send_stream(
        const uint8_t to[4],
        uint16_t source_port,
        uint16_t destination_port,
        const uint8_t* bytes,
        std::size_t size
    );

    /// Takes the next packet that arrived for this client.
    ///
    /// Its bytes stay valid until the next take or pump on this route.
    ///
    /// @param[out] packet receives the packet; unchanged when none is waiting
    /// @return false when none is waiting
    [[nodiscard]] bool take(oa::netgame::sock::OverlayPacket& packet);

    /// Advances the relay connection without waiting.
    ///
    /// A relay that cannot be reached is reported through the notice, once.
    void pump();

  private:

    /// Calls the notice, the first time only until the route starts again.
    void show_failure();

    Tunnel tunnel_{};
    OverlayLaunch launch_{};
    std::vector<uint8_t> held_{};
    OverlayRouteNotice notice_{};
    void* notice_context_{};
    bool installed_{};
    bool failure_shown_{};
};

/// Installs one battle's route on the shared socket layer.
///
/// A route already installed is removed first. When the relay cannot be
/// opened, the notice is called and no route is installed.
///
/// @param launch the overlay fields of this battle
/// @param notice called once when the relay cannot be reached; may be null
/// @param notice_context passed to notice
void install_overlay_route(
    const OverlayLaunch& launch, OverlayRouteNotice notice, void* notice_context = nullptr
);

/// Removes the route install_overlay_route installed, if one is installed.
void remove_overlay_route();

/// Advances the installed route without waiting, if one is installed.
void pump_overlay_route();

} // namespace oa::boneyards::tunnel
