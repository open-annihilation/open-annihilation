// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scripted in-memory server behind Rover's fake socket table, shared by
// rover-link and rover-kingdoms-login.
#pragma once

#include "oa/rover/platform.h"

#include <stdint.h>

namespace oa::rover::test {

enum class ScriptedRole { None, YardMaster, Boneyard };

struct ScriptedStream;

/// Called on the link thread inside fake_send for each complete deciphered client record.
using ScriptedAnswerFn =
    void (*)(ScriptedRole role, ScriptedStream& stream, const char* record, void* context);

/// Parameters for one scripted in-memory server run.
struct ScriptedServerConfig {
    uint16_t yard_port{};
    uint16_t boneyard_port{};
    ScriptedAnswerFn answer{};
    void* context{};
};

/// Configures the scripted server and installs its fake TCP callbacks onto `platform`.
///
/// Copies `native` into `platform`, replaces its TCP socket entries with the in-memory server's
/// fake callbacks, and resets all streams and connection stats.
///
/// @param[out] platform platform table to populate
/// @param native underlying native platform table supplying the clock and non-TCP callbacks
/// @param config ports and record callback for the scripted server
void scripted_server_install(
    RoverPlatform& platform, const RoverPlatform* native, const ScriptedServerConfig& config
);

/// Resets recorded connection flags and ports without reinstalling the platform table.
void scripted_server_reset_stats();

/// Queues a server record onto `stream`, enciphered with the stream's cipher counter.
///
/// Must be called from the `ScriptedAnswerFn` callback while the network lock is held.
///
/// @param[in,out] stream target connection stream
/// @param record complete wire record text
void scripted_server_reply(ScriptedStream& stream, const char* record);

/// Returns true once a YardMaster stream has been closed since the last reset.
///
/// @return whether the yard master link closed
bool scripted_server_yard_master_closed();

/// Returns the last non-boneyard port passed to tcp_connect_start since the last reset.
///
/// @return dialled yard master port, or 0 if none
uint16_t scripted_server_dialled_yard_port();

} // namespace oa::rover::test
