// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/ui/frontend/dialogs.hpp"

namespace oa::kingdoms::ui::screens_options {
namespace messages = frontend::messages;

/// Resets chat, timing, scrolling and input, preserving the live match speed.
void interface_defaults(messages::InterfaceSettings& settings);
/// Connects the Music controls to their settings and sets the slider scale.
void bind_music(
    frontend::MusicMenu& page, oa_ref32 options, const frontend::screens::ScreenHooks& panels
);
/// Enables music at its starting level.
void music_defaults(messages::MusicSettings& settings);
/// Enables sound and speech at the starting level.
void sound_defaults(messages::SoundSettings& settings);
/// Resets the picture settings for the active language.
void defs_init_language_defaults(messages::VisualSettings& settings, bool german);
} // namespace oa::kingdoms::ui::screens_options
