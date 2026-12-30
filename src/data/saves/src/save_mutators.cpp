// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/saves/save_mutators.hpp"

#include "account_blob.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>

namespace oa::data::saves {

bool write_account_text(
    save_bank::Bank* bank,
    std::string_view account,
    std::string_view blob,
    std::string_view text,
    std::size_t most
) {
    if (bank == nullptr || text.empty() || text.size() > most)
        return false;
    // The names are whole string literals, so data() is NUL-terminated.
    std::ignore = save_bank::bank_open_account(bank, account.data());
    if (save_bank::bank_find_blob_name(bank, blob.data(), true) < 0)
        return false;
    save_bank::bank_open_blob_name(bank, blob.data());
    save_bank::bank_blob_seek(bank, 0);
    const auto bytes = static_cast<uint32_t>(text.size());
    return save_bank::bank_blob_write(bank, text.data(), bytes) == bytes;
}

std::optional<std::string> read_account_text(
    save_bank::Bank* bank, std::string_view account, std::string_view blob, std::size_t most
) {
    if (bank == nullptr)
        return std::nullopt;
    // Opening an absent account creates an empty one, which reads as none.
    // An empty account is left out of a save's bytes.
    std::ignore = save_bank::bank_open_account(bank, account.data());
    if (save_bank::bank_find_blob_name(bank, blob.data(), false) < 0)
        return std::nullopt;
    // A blob that was created and never written has no bytes. That reads as
    // none, the same as a save that has no such blob.
    std::ignore = save_bank::bank_open_blob_name(bank, blob.data());
    const int32_t blob_bytes = save_bank::bank_blob_size(bank);
    if (blob_bytes <= 0)
        return std::nullopt;
    if (static_cast<std::size_t>(blob_bytes) > most)
        return std::nullopt;
    std::string text(static_cast<std::size_t>(blob_bytes), '\0');
    save_bank::bank_blob_seek(bank, 0);
    const auto wanted = static_cast<uint32_t>(blob_bytes);
    if (save_bank::bank_blob_read(bank, text.data(), wanted) != wanted)
        return std::nullopt;
    return text;
}

bool save_write_mutators(Bank* bank, std::string_view loadout_text) {
    return write_account_text(
        bank, mutators_key::account, mutators_key::loadout, loadout_text, save_mutators_most_bytes
    );
}

std::optional<std::string> save_read_mutators(Bank* bank) {
    return read_account_text(
        bank, mutators_key::account, mutators_key::loadout, save_mutators_most_bytes
    );
}

} // namespace oa::data::saves
