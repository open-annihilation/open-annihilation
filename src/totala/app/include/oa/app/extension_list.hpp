// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list of the extensions that fill the Total Annihilation table, whose
// hooks extension_list.cpp combines by the rules extension.hpp gives. A
// second extension that fills frontend_game, or frontend_states, stops the
// list from running with an error that names both.
#pragma once

#include "oa/app/extension.hpp"
#include "oa/app/shell/extension_list.hpp"

#include <memory>
#include <span>

namespace oa::app {

/// Makes the Total Annihilation table's state.
///
/// @return the state
[[nodiscard]] std::unique_ptr<ExtensionListState<Extension>>
make_extension_list_state(const Extension*);

/// Returns the Total Annihilation extensions the build registered, in the
/// order the game combines them: an extension after every registered
/// extension its library links, the rest in the order they were registered.
///
/// Defined in the source the build generates from the registrations
/// (cmake/OaExtensions.cmake); empty when none is registered.
///
/// @return the extensions, which live as long as the process
[[nodiscard]] std::span<const RegisteredExtension<Extension>> registered_extensions() noexcept;

} // namespace oa::app
