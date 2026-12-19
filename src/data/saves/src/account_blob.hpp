// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One text blob in a named account of a save: the engine's own accounts,
// which the original games do not read.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace oa::data::saves {

/// Writes one blob of text into an account, opening the account.
///
/// @param[in,out] bank the save being written; the account is left open
/// @param account the account's name, NUL-terminated
/// @param blob the blob's name, NUL-terminated
/// @param text the text; empty, or longer than `most`, is refused
/// @param most the most bytes the blob may hold
/// @return false when the text is refused or the blob cannot be written
bool write_account_text(
    save_bank::Bank* bank,
    std::string_view account,
    std::string_view blob,
    std::string_view text,
    std::size_t most
);

/// Reads one blob of text from an account.
///
/// An absent account or blob, an empty blob, or one over `most` reads as none.
///
/// @param[in,out] bank a save read whole; the account is left open when present
/// @param account the account's name, NUL-terminated
/// @param blob the blob's name, NUL-terminated
/// @param most the most bytes the blob may hold
/// @return the text, or nullopt
[[nodiscard]] std::optional<std::string> read_account_text(
    save_bank::Bank* bank, std::string_view account, std::string_view blob, std::size_t most
);

} // namespace oa::data::saves
