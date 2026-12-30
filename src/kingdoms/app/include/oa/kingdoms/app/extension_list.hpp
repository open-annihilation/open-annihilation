// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list of the extensions that fill Kingdoms' table, for one run of
// Kingdoms. It is combined by the rules extension.hpp gives.
#pragma once

#include "oa/app/shell/extension_list.hpp"
#include "oa/kingdoms/app/extension.hpp"

#include <memory>
#include <span>

namespace oa::kingdoms::app {

using RegisteredExtension = oa::app::RegisteredExtension<Extension>;
using ExtensionList = oa::app::ExtensionList<Extension>;

/// Makes the Kingdoms table's state.
///
/// @return the state
[[nodiscard]] std::unique_ptr<oa::app::ExtensionListState<Extension>>
make_extension_list_state(const Extension*);

/// Returns the Kingdoms extensions this build registered, in the order the
/// game combines them: an extension after every registered extension its
/// library links, the rest in the order they were registered.
///
/// Defined in the source the build generates from the registrations
/// (cmake/OaExtensions.cmake); empty when none is registered.
///
/// @return the extensions, which live as long as the process
[[nodiscard]] std::span<const RegisteredExtension> registered_extensions() noexcept;

} // namespace oa::kingdoms::app
