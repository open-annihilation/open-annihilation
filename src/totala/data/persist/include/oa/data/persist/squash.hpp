// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// SQSH block codec used by the savegame bank. The codec lives in the shared
// saved-game bank; these names are that codec.
#pragma once

#include "oa/data/save_bank/squash.hpp"

namespace oa::data::persist {

using save_bank::squash_magic;
using save_bank::squash_header_bytes;
using save_bank::squash_writer_version;
using save_bank::SquashType;
using save_bank::squash_type_limit;
using save_bank::SquashStatus;
using save_bank::squash_status_name;
using save_bank::squash_bound;
using save_bank::squash_unpacked_size;
using save_bank::squash_pack;
using save_bank::squash_unpack;

namespace squash_field {
using save_bank::squash_field::magic;
using save_bank::squash_field::version;
using save_bank::squash_field::type;
using save_bank::squash_field::scrambled;
using save_bank::squash_field::packed_size;
using save_bank::squash_field::unpacked_size;
using save_bank::squash_field::checksum;
} // namespace squash_field

} // namespace oa::data::persist
