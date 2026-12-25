// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening a web address for an extension of either game: whether this machine
// can, and the request itself. The running game installs where the address
// goes (web_address_opener.hpp).
#pragma once

namespace oa::app {

/// Tells whether this machine can open a web address in the system's browser.
///
/// The answer is no on a Steam Deck in Game Mode, which has no browser to
/// hand an address to. A Steam Deck in its desktop session answers yes, and
/// so does every other machine, including one running Steam's Big Picture.
///
/// It is not a hook: the engine does not call it, and no extension fills it.
///
/// @return whether open_web_address can hand an address to the system's
///         browser
[[nodiscard]] bool web_address_available() noexcept;

/// Opens an http or https address in the system's browser.
///
/// Accepts an address whose scheme is http or https, in either letter case,
/// with a host after "://", and refuses a null or empty address, any other
/// scheme, a missing scheme, a user name or password before the host, and
/// an ASCII control, a space or a backslash anywhere. A refused address is
/// not handed on. The address handed on is the one given, unchanged. A
/// machine that cannot open one (web_address_available is false) opens
/// nothing. In a run nobody watches (a check, --mcp, --fark, CI, no real
/// video) it is logged, not opened.
///
/// It is not a hook: the engine does not call it, and no extension fills it.
/// A call may come from any hook.
///
/// @param address the address, read for this call only; null is refused
/// @return true when the address was opened, or recorded in a run nobody watches
[[nodiscard]] bool open_web_address(const char* address);

} // namespace oa::app
