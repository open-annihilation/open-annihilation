// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Turns one installed graphics-pack folder into a lookup. Called only when
// the picture claims programmable materials. With that claim off, nothing
// is read and nothing is allocated.

#pragma once

#include "oa/present/materials.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace oa::present::materials {

/// Reads an installed pack folder into a lookup.
///
/// `folder` is the pack's own folder, the one that holds `oagfx.yaml`, not
/// the Graphics folder above it. Each asset is installed under its original
/// with the pack's id and priority. The shader file, when named, is read
/// and discarded: the text is stored by the pack and is not run.
///
/// A `file` or `shader` path that contains a colon, a backslash, or a `.`
/// or `..` segment is refused before it is joined onto `folder`.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and the folder is not opened.
///
/// @param folder the installed pack folder
/// @param programmable_materials the picture claims programmable materials
/// @param[out] error why the folder was not loaded; cleared on success and
///             when `programmable_materials` is false
/// @return the lookup, or null when the claim is off or the folder cannot be read
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folder(
    const std::filesystem::path& folder, bool programmable_materials, std::string& error
);

} // namespace oa::present::materials
