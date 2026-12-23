// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TCP streams: a listener on this machine's loopback address, the
// connections it accepts, and an outbound connection to any IPv4 address.
// All are non-blocking, and read and written without waiting. They are
// served by socket_host.cpp, the one source that calls the system's socket
// functions, with the same sockets as network play's: Winsock 1.1 on
// Windows 95, Winsock 2 on Windows from Windows XP on, and the system's
// sockets elsewhere.
#pragma once

#include "oa/netgame/socket/stream_socket.hpp"
