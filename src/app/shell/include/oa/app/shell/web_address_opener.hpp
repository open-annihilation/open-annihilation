// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The engine's own way to open one web address: the scheme rules, then an
// opener the caller gives. An extension does not see this. It calls
// web_address_available and open_web_address(const char*) in
// web_address.hpp, and those hand an accepted address to the opener the
// running game installed: the system's browser in a run someone watches,
// else a record of the request (install_run_web_links in web_link.hpp).
#pragma once

namespace oa::app {

/// Opens one web address for the engine.
struct WebAddressOpener {
    void* context{};
    /// Opens `address` and returns false when it could not be opened.
    /// `context` is WebAddressOpener::context. Null opens nothing. It does
    /// not throw.
    bool (*open)(void* context, const char* address){};
};

/// Opens an http or https address through `opener`.
///
/// Accepts an address whose scheme is http or https, in either letter case,
/// with a body after "://", and refuses a null or empty address, any other
/// scheme, a missing scheme and a body that holds an ASCII control or a
/// space. A refused address is not handed to the opener. The address that
/// is handed over is the one given, unchanged. This does not ask whether
/// the machine can open one: a test passes a stub opener, and
/// open_web_address(const char*) calls it after web_address_available.
///
/// @param address the address, read for this call only; null is refused
/// @param opener the opener; a null open function refuses the address
/// @return true when the opener opened the address
[[nodiscard]] bool open_web_address_with(const char* address, const WebAddressOpener& opener);

/// Installs the opener open_web_address(const char*) hands an accepted
/// address to, in place of the one installed before.
///
/// Each game installs its web link hooks as it starts
/// (install_run_web_links) and takes them away as it ends
/// (uninstall_web_address_opener). An empty opener, which is also the one before any is installed, opens
/// nothing, so an address asked for without a running game reaches no
/// browser.
///
/// @param opener the opener; it is copied, and its context must outlive the
///     installation
void install_web_address_opener(const WebAddressOpener& opener) noexcept;

/// Returns the opener open_web_address(const char*) hands an accepted
/// address to.
///
/// @return the opener install_web_address_opener installed last, or an empty
///     one
[[nodiscard]] WebAddressOpener installed_web_address_opener() noexcept;

/// Takes `mine` away if it is the installed opener, and leaves another
/// run's opener in place.
///
/// @param mine the opener a run installed; its open function and context
///     are compared
void uninstall_web_address_opener(const WebAddressOpener& mine) noexcept;

} // namespace oa::app
