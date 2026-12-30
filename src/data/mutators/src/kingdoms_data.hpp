// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ctx.kingdoms: inline weapons, damage categories and build-menu grants.
#pragma once

struct lua_State;

namespace oa::data::mutators {

class Collections;
class Menus;

/// Sets `kingdoms` on a hook context.
///
/// The objects must outlive the sandbox. A script that keeps the value uses
/// it only while that mutator's turn is running.
///
/// @param state state that holds the context table
/// @param ctx_index stack index of the context table
/// @param collections documents and journal of the turn
/// @param menus whether this turn may write build menus
void set_context_kingdoms(lua_State* state, int ctx_index, Collections& collections, Menus& menus);

} // namespace oa::data::mutators
