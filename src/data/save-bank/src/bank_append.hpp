// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Appending to a bank's tables without looking for the name first, for a
// caller that already knows it is absent.
#pragma once

#include "oa/data/save_bank/bank.hpp"

#include <cstdint>

namespace oa::data::save_bank::detail {

/// Appends an empty account with no open blob; the open account stays as it is.
///
/// @param[in,out] accounts account table without an account of that name
/// @param name account name; copied
/// @return account index, or -1 when an allocation fails
int32_t append_account(BankAccounts* accounts, const char* name);

/// Appends an unset field.
///
/// @param[in,out] account account without a field of that name
/// @param name field name; copied
/// @return field index, or -1 when an allocation fails
int32_t append_field(BankAccount* account, const char* name);

/// Appends an empty blob; the open blob stays as it is.
///
/// @param[in,out] account account without a blob of that id or name
/// @param id blob id; 0 for a blob addressed by name
/// @param name blob name, copied; null for a blob addressed by id
/// @return blob index, or -1 when an allocation fails
int32_t append_blob(BankAccount* account, int32_t id, const char* name);

/// Frees a field's text, if it holds one, before another value replaces it.
///
/// @param[in,out] field field about to be set
void release_text(BankField* field);

} // namespace oa::data::save_bank::detail
