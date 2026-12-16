// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sorted command registration for a match.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::console {

#pragma pack(push, 1)

/// Names and handlers are one-based references into the owner's catalogues.
/// A zero name ends a registration list. A zero fallback handler disables it.
struct CommandBinding {
    oa_ref32 name{};
    oa_ref32 handler{};
    uint32_t mask{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CommandBinding, 12);
OA_ASSERT_OFFSET(CommandBinding, name, 0);
OA_ASSERT_OFFSET(CommandBinding, handler, 4);
OA_ASSERT_OFFSET(CommandBinding, mask, 8);

struct CommandLine;
struct CommandContext;
using CommandHandler = void (*)(CommandContext&, const CommandLine&);

/// The owner reserves one row per registration, including case variants.
/// Startup has 49 option, 10 cheat and 55 developer entries. AI adds three.
/// Match input adds 44 names for 43 handlers.
struct CommandTable {
    std::span<const char* const> names{};
    std::span<const CommandHandler> handlers{};
    std::span<CommandBinding> rows{};
    size_t count{};
    uint8_t flag{};
    oa_ref32 fallback{};
    uint32_t fallback_mask{};
};

/// Inserts before case-insensitive peers or replaces an exact first match.
/// @param[in,out] table sorted command storage
/// @param binding name, handler and class mask
void console_register_command(CommandTable& table, CommandBinding binding);

/// Registers rows in order, stopping at a zero name.
/// @param[in,out] table sorted command storage
/// @param rows registrations including the terminator
void console_register_command_list(CommandTable& table, std::span<const CommandBinding> rows);
} // namespace oa::kingdoms::ui::console
