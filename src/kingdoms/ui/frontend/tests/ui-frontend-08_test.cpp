// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive paths, the shared caret and front-end startup.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::ui::frontend::BattleMenu;
using oa::kingdoms::ui::frontend::DesktopSize;
using oa::kingdoms::ui::frontend::FrontendBootHooks;
using oa::kingdoms::ui::frontend::FrontendBootInput;
using oa::kingdoms::ui::frontend::FrontendBootState;
using oa::kingdoms::ui::frontend::MainMenu;
using oa::kingdoms::ui::frontend::SavedOptions;
using oa::kingdoms::ui::frontend::main_menu_methods;
using oa::kingdoms::ui::frontend::ui_accept_path_character;
using oa::kingdoms::ui::frontend::ui_boot_frontend;
using oa::kingdoms::ui::frontend::ui_boot_scheduled_step;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMessage;
using oa::kingdoms::KingdomsUi;

// Reference cases, generated: set ngqktnggpj, 67 cases. Do not edit by hand.
enum AcceptPathBuffer : int8_t { accept_path_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AcceptPathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AcceptPathCase {
    const char* name{};
    AcceptPathRef text_ref{};
    uint8_t text_chars[40]{};
    uint8_t result{};
};

inline constexpr AcceptPathCase accept_path_cases[] = {
    {"text C:<5c>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>foo",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text c:<5c>foo",
     {accept_path_text, 1},
     {99u, 58u, 92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>foo<20>bar",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 32u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>foo.txt",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 46u, 116u, 120u, 116u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u, 0u},
     1u},
    {"text C:<5c>a-b",
     {accept_path_text, 1},
     {67u, 58u, 92u, 97u, 45u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>a_b",
     {accept_path_text, 1},
     {67u, 58u, 92u, 97u, 95u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>foo<5c>bar",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 92u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>.",
     {accept_path_text, 1},
     {67u, 58u, 92u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>..",
     {accept_path_text, 1},
     {67u, 58u, 92u, 46u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>foo<20>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text D:<5c>Maps<5c>x.kmp",
     {accept_path_text, 1},
     {68u, 58u, 92u, 77u, 97u, 112u, 115u, 92u, 120u, 46u, 107u, 109u, 112u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u,   0u,   0u,  0u,   0u,  0u,   0u,   0u,   0u,
      0u,  0u,  0u,  0u,  0u,  0u,   0u,   0u,  0u,   0u,  0u,   0u},
     1u},
    {"text C:<5c>foo<5c>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>A",
     {accept_path_text, 1},
     {67u, 58u, 92u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>9",
     {accept_path_text, 1},
     {67u, 58u, 92u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>[",
     {accept_path_text, 1},
     {67u, 58u, 92u, 91u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>@",
     {accept_path_text, 1},
     {67u, 58u, 92u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>~",
     {accept_path_text, 1},
     {67u, 58u, 92u, 126u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>`",
     {accept_path_text, 1},
     {67u, 58u, 92u, 96u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>{",
     {accept_path_text, 1},
     {67u, 58u, 92u, 123u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c><20>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>0",
     {accept_path_text, 1},
     {67u, 58u, 92u, 48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>a",
     {accept_path_text, 1},
     {67u, 58u, 92u, 97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>z",
     {accept_path_text, 1},
     {67u, 58u, 92u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text Z:<5c>foo",
     {accept_path_text, 1},
     {90u, 58u, 92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c>Z",
     {accept_path_text, 1},
     {67u, 58u, 92u, 90u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text A:<5c>",
     {accept_path_text, 1},
     {65u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text a:<5c>",
     {accept_path_text, 1},
     {97u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text z:<5c>",
     {accept_path_text, 1},
     {122u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,   0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u},
    {"text C:<5c><20>$%'-_@~`!(){}^#&+,;=[].",
     {accept_path_text, 1},
     {67u, 58u,  92u,  32u, 36u, 37u, 39u, 45u, 95u, 64u, 126u, 96u, 33u, 40u,
      41u, 123u, 125u, 94u, 35u, 38u, 43u, 44u, 59u, 61u, 91u,  93u, 46u, 0u,
      0u,  0u,   0u,   0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,   0u},
     1u},
    {"text empty",
     {accept_path_text, 1},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text @:<5c>",
     {accept_path_text, 1},
     {64u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text [:<5c>",
     {accept_path_text, 1},
     {91u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text `:<5c>",
     {accept_path_text, 1},
     {96u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text {:<5c>",
     {accept_path_text, 1},
     {123u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,   0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:/foo",
     {accept_path_text, 1},
     {67u, 58u, 47u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text foo",
     {accept_path_text, 1},
     {102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text AB:<5c>foo",
     {accept_path_text, 1},
     {65u, 66u, 58u, 92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text 1:<5c>foo",
     {accept_path_text, 1},
     {49u, 58u, 92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:foo",
     {accept_path_text, 1},
     {67u, 58u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text <5c><5c>server<5c>share",
     {accept_path_text, 1},
     {92u, 92u, 115u, 101u, 114u, 118u, 101u, 114u, 92u, 115u, 104u, 97u, 114u, 101u,
      0u,  0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u,  0u,   0u,
      0u,  0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u},
     0u},
    {"text C:<5c>foo*",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 42u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>foo?",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 63u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>foo|bar",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 124u, 98u, 97u, 114u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,   0u,  0u,  0u,   0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,   0u,  0u,  0u,   0u, 0u},
     0u},
    {"text C:<5c>foo<5c><09>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 92u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><5c>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>foo:bar",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 58u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>foo:bar<5c>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 102u, 111u, 111u, 58u, 98u, 97u, 114u, 92u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,  0u,  0u,   0u,  0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u,   0u,   0u,  0u,  0u,  0u,   0u,  0u},
     0u},
    {"text C:<5c>/",
     {accept_path_text, 1},
     {67u, 58u, 92u, 47u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>:",
     {accept_path_text, 1},
     {67u, 58u, 92u, 58u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><7f>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 127u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><80>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 128u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><ff>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><5c>x",
     {accept_path_text, 1},
     {67u, 58u, 92u, 92u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>a<5c><5c>b",
     {accept_path_text, 1},
     {67u, 58u, 92u, 97u, 92u, 92u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C",
     {accept_path_text, 1},
     {67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:",
     {accept_path_text, 1},
     {67u, 58u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text <5c>",
     {accept_path_text, 1},
     {92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><22>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 34u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><",
     {accept_path_text, 1},
     {67u, 58u, 92u, 60u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 62u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>/x",
     {accept_path_text, 1},
     {67u, 58u, 92u, 47u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>:x",
     {accept_path_text, 1},
     {67u, 58u, 92u, 58u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c>a:<5c>b",
     {accept_path_text, 1},
     {67u, 58u, 92u, 97u, 58u, 92u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text 9:<5c>",
     {accept_path_text, 1},
     {57u, 58u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"text C:<5c><01>",
     {accept_path_text, 1},
     {67u, 58u, 92u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"empty after a letter",
     {accept_path_text, 1},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
};
// End of reference cases ngqktnggpj.

const char k_methods_unset = 0;

struct BootProbe {
    std::vector<std::string> calls;
    char platform_token = 0;
    char lock_token = 0;
    uint32_t speed_options = 0;
    char* base_dir = nullptr;
    KingdomsMessage* messages = nullptr;
    void* platform_read = nullptr;
    void* platform_released = nullptr;
    void* lock_bound = nullptr;
    KingdomsUi* created_ui = nullptr;
    KingdomsUi* ui_reloaded = nullptr;
    KingdomsUi* ui_bold = nullptr;
    uint8_t* palette = nullptr;
    uint8_t* palette_reloaded = nullptr;
    uint8_t* palette_replaced = nullptr;
    int32_t clear_value = -1;
    int32_t named_value = -1;
    int32_t finish_value = -1;
    int finish_count = 0;
    int32_t load_mode = -1;
    int32_t replace_origin = -1;
    int32_t replace_count = -1;
    uint32_t palette_key = 0;
    int32_t bold_left = -1;
    int32_t bold_top = -1;
    int32_t bold_width = -1;
    int32_t bold_height = -1;
    const char* palette_dir = nullptr;
    const char* palette_name = nullptr;
    const char* palette_kind = nullptr;
    const char* anims = nullptr;
    const char* sounds = nullptr;
    uint32_t cursor = 0;
    uint32_t sound_loader = 0;
    void (*scheduled)() = nullptr;
    int32_t schedule_value = -1;
    int32_t mark = 0;
    int32_t lobby = 0;
    int32_t explain = 0;
    uint32_t join[6]{};
    const char* report = nullptr;
    uint32_t hud_mission = 0;
    uint8_t* hud_anchor = nullptr;
    int32_t clear_entered = -1;
    const MainMenu* constructed = nullptr;
    const void* methods_at_construct = &k_methods_unset;
    const char* menu_file = nullptr;
    int32_t menu_flag = -1;
    const MainMenu* chosen = nullptr;
    const void* methods_at_choose = nullptr;
    void* logo_player = nullptr;
    const char* logo_path = nullptr;
    int32_t battle_kind = -1;
    int32_t battle_flag = -1;
    DesktopSize desk{};

    void note(const char* name) { calls.emplace_back(name); }
};

SavedOptions* boot_create_options(void* context, SavedOptions* storage) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("create_options");
    storage->speed_options = 0x76543210u;
    return storage;
}

void boot_prepare(void* context) {
    static_cast<BootProbe*>(context)->note("prepare");
}

int32_t boot_view_width(void* context) {
    static_cast<BootProbe*>(context)->note("view_width");
    return 640;
}

int32_t boot_view_height(void* context) {
    static_cast<BootProbe*>(context)->note("view_height");
    return 480;
}

void boot_clear_net(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("clear_net");
    probe.clear_value = value;
}

void boot_play_named(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("play_named");
    probe.named_value = value;
}

void boot_scan_base(void* context, char* base_dir) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("scan_base");
    probe.base_dir = base_dir;
}

void boot_snap_speed(void* context, uint32_t speed_options) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("snap_speed");
    probe.speed_options = speed_options;
}

void boot_load_effect_art(void* context) {
    static_cast<BootProbe*>(context)->note("load_effect_art");
}

void boot_report_audio(void* context) {
    static_cast<BootProbe*>(context)->note("report_audio");
}

void boot_alloc_movie(void* context) {
    static_cast<BootProbe*>(context)->note("alloc_movie_player");
}

void boot_init_packets(void* context, KingdomsMessage* messages) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("init_packets");
    probe.messages = messages;
}

void boot_register_labels(void* context) {
    static_cast<BootProbe*>(context)->note("register_labels");
}

void boot_read_render(void* context) {
    static_cast<BootProbe*>(context)->note("read_render_info");
}

void boot_defs_a(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_a");
}

void boot_defs_b(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_b");
}

void boot_defs_c(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_c");
}

void boot_units(void* context) {
    static_cast<BootProbe*>(context)->note("start_unit_files");
}

KingdomsUi* boot_create_ui(void* context, KingdomsUi* storage) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("create_ui");
    probe.created_ui = storage;
    return storage;
}

uint32_t
boot_compose(void* context, char*, const char* directory, const char* name, const char* kind) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("compose_palette");
    probe.palette_dir = directory;
    probe.palette_name = name;
    probe.palette_kind = kind;
    return 7;
}

void boot_build(
    void* context, uint32_t key, char*, const char* directory, const char* name, const char* kind
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("build_path");
    probe.palette_key = key;
    probe.palette_dir = directory;
    probe.palette_name = name;
    probe.palette_kind = kind;
}

std::unique_ptr<uint8_t[]> boot_load(void* context, char*, int32_t mode) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("load_palette");
    probe.load_mode = mode;
    auto file = std::make_unique<uint8_t[]>(1);
    probe.palette = file.get();
    return file;
}

void boot_reload(void* context, KingdomsUi* interface_object, uint8_t* file) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("reload_fonts");
    probe.ui_reloaded = interface_object;
    probe.palette_reloaded = file;
}

void boot_replace(void* context, uint8_t* file, int32_t origin, int32_t count) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("replace_palette");
    probe.palette_replaced = file;
    probe.replace_origin = origin;
    probe.replace_count = count;
}

void* boot_platform(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("platform_object");
    return &probe.platform_token;
}

DesktopSize* boot_desktop(void* context, void* platform) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("read_desktop");
    probe.platform_read = platform;
    probe.desk.width = 800;
    probe.desk.height = 600;
    return &probe.desk;
}

void boot_bold(
    void* context,
    KingdomsUi* interface_object,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("load_bold");
    probe.ui_bold = interface_object;
    probe.bold_left = left;
    probe.bold_top = top;
    probe.bold_width = width;
    probe.bold_height = height;
}

void boot_anims(void* context, KingdomsUi* interface_object, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    OA_CHECK(interface_object == probe.created_ui);
    probe.note("forward_anims");
    probe.anims = path;
}

void* boot_lock(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("text_lock");
    return &probe.lock_token;
}

void boot_bind(void* context, void* lock, KingdomsUi* interface_object) {
    auto& probe = *static_cast<BootProbe*>(context);
    OA_CHECK(interface_object == probe.created_ui);
    probe.note("bind_ui");
    probe.lock_bound = lock;
}

void boot_cursors(void* context) {
    static_cast<BootProbe*>(context)->note("load_cursors");
}

void boot_music(void* context) {
    static_cast<BootProbe*>(context)->note("load_music");
}

void boot_window(void* context) {
    static_cast<BootProbe*>(context)->note("platform_window");
}

void boot_cursor(void* context, uint32_t token) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("cursor_token");
    probe.cursor = token;
}

void boot_sound_loader(void* context, KingdomsUi* interface_object, uint32_t loader) {
    auto& probe = *static_cast<BootProbe*>(context);
    OA_CHECK(interface_object == probe.created_ui);
    probe.note("forward_sound_loader");
    probe.sound_loader = loader;
}

void boot_sounds(void* context, KingdomsUi* interface_object, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    OA_CHECK(interface_object == probe.created_ui);
    probe.note("forward_sounds");
    probe.sounds = path;
}

void boot_dialogue(void* context) {
    static_cast<BootProbe*>(context)->note("open_dialogue");
}

void boot_release(void* context, void* platform) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("release_platform");
    probe.platform_released = platform;
}

void boot_session(void* context) {
    static_cast<BootProbe*>(context)->note("alloc_session");
}

void boot_mark(void* context, int32_t mark) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("mark_step");
    probe.mark = mark;
}

void boot_schedule(void* context, void (*step)(), int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("schedule");
    probe.scheduled = step;
    probe.schedule_value = value;
}

int32_t boot_lobby(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("lobby_names");
    return probe.lobby;
}

int32_t boot_explain(
    void* context,
    uint32_t first,
    uint32_t second,
    uint32_t third,
    uint32_t fourth,
    uint32_t seat,
    int32_t tail
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("explain_join");
    probe.join[0] = first;
    probe.join[1] = second;
    probe.join[2] = third;
    probe.join[3] = fourth;
    probe.join[4] = seat;
    probe.join[5] = static_cast<uint32_t>(tail);
    return probe.explain;
}

struct JoinStopped {};

[[noreturn]] void boot_report(void* context, const char* text) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("report_join");
    probe.report = text;
    throw JoinStopped{};
}

void boot_hud(void* context, uint32_t mission, uint8_t* anchor) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("open_hud");
    probe.hud_mission = mission;
    probe.hud_anchor = anchor;
}

void boot_clear_entered(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("clear_entered");
    probe.clear_entered = value;
}

void boot_console(void* context) {
    static_cast<BootProbe*>(context)->note("open_console");
}

void boot_construct(void* context, MainMenu* menu, const char* file, int32_t flag) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("construct_menu");
    probe.constructed = menu;
    probe.methods_at_construct = menu->methods;
    probe.menu_file = file;
    probe.menu_flag = flag;
}

void boot_choose(void* context, MainMenu* menu) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("choose_skirmish");
    probe.chosen = menu;
    probe.methods_at_choose = menu->methods;
}

void boot_logo(void* context, void* player, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("play_logo");
    probe.logo_player = player;
    probe.logo_path = path;
}

void boot_battle(void* context, BattleMenu*, int32_t kind, int32_t flag) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("open_battle");
    probe.battle_kind = kind;
    probe.battle_flag = flag;
}

void boot_finish(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("finish");
    probe.finish_value = value;
    ++probe.finish_count;
}

void bind_boot(FrontendBootHooks& hooks, BootProbe& probe) {
    hooks.context = &probe;
    hooks.create_options = boot_create_options;
    hooks.prepare = boot_prepare;
    hooks.view_width = boot_view_width;
    hooks.view_height = boot_view_height;
    hooks.clear_net = boot_clear_net;
    hooks.play_named = boot_play_named;
    hooks.scan_base = boot_scan_base;
    hooks.snap_speed = boot_snap_speed;
    hooks.load_effect_art = boot_load_effect_art;
    hooks.report_audio = boot_report_audio;
    hooks.alloc_movie_player = boot_alloc_movie;
    hooks.init_packets = boot_init_packets;
    hooks.register_labels = boot_register_labels;
    hooks.read_render_info = boot_read_render;
    hooks.load_defs_a = boot_defs_a;
    hooks.load_defs_b = boot_defs_b;
    hooks.load_defs_c = boot_defs_c;
    hooks.start_unit_files = boot_units;
    hooks.create_ui = boot_create_ui;
    hooks.compose_palette = boot_compose;
    hooks.build_path = boot_build;
    hooks.load_palette_file = boot_load;
    hooks.reload_fonts = boot_reload;
    hooks.replace_palette = boot_replace;
    hooks.platform_object = boot_platform;
    hooks.read_desktop = boot_desktop;
    hooks.load_bold = boot_bold;
    hooks.forward_anims = boot_anims;
    hooks.text_lock = boot_lock;
    hooks.bind_ui = boot_bind;
    hooks.load_cursors = boot_cursors;
    hooks.load_music = boot_music;
    hooks.platform_window = boot_window;
    hooks.cursor_token = boot_cursor;
    hooks.forward_sound_loader = boot_sound_loader;
    hooks.forward_sounds = boot_sounds;
    hooks.open_dialogue = boot_dialogue;
    hooks.release_platform = boot_release;
    hooks.alloc_session = boot_session;
    hooks.mark_step = boot_mark;
    hooks.schedule_step = boot_schedule;
    hooks.lobby_names = boot_lobby;
    hooks.explain_join = boot_explain;
    hooks.report_join = boot_report;
    hooks.open_hud = boot_hud;
    hooks.clear_entered = boot_clear_entered;
    hooks.open_console = boot_console;
    hooks.construct_menu = boot_construct;
    hooks.choose_skirmish = boot_choose;
    hooks.play_logo = boot_logo;
    hooks.open_battle = boot_battle;
    hooks.finish = boot_finish;
}

struct BootCase {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    FrontendBootState state{};
    FrontendBootInput input{};
    BootProbe probe{};
};

void prepare_case(BootCase& item) {
    item.game->input_block = 0x55;
    item.game->local_seat = 4;
    item.game->send_enable = 0x80;
    item.game->restart = 1;
    item.game->movie_index = 4;
    item.game->mission_script = 9;
    item.game->mission_object = 0x22222222u;
    item.game->movie_due = 0x12345678u;
    item.game->sea_level = 0x5a;
    item.game->base_dir[0] = 'K';
    item.state.join_word = 0x0100;
    item.state.sea_mark = 9;
    item.state.movie_hold[0] = 4;
    item.state.movie_hold[1] = 5;
    item.state.movie_hold[2] = 6;
    item.state.view_width = 98;
    item.state.view_height = 97;
    item.state.saved_view_width = 96;
    item.state.saved_view_height = 95;
    item.input.player_name = "ABCDEFGHIJKLMNOPQRST";
    item.input.listed_name = "Taros";
    item.input.cursor_token = 0x11111111u;
    item.input.movie_player = reinterpret_cast<void*>(static_cast<uintptr_t>(0x33333333u));
    item.input.join_words[0] = 11;
    item.input.join_words[1] = 22;
    item.input.join_words[2] = 33;
    item.input.join_words[3] = 44;
}

bool boot_returns(BootCase& item) {
    FrontendBootHooks hooks;
    bind_boot(hooks, item.probe);
    try {
        ui_boot_frontend(*item.game, item.state, item.input, hooks);
        return true;
    } catch (const JoinStopped&) {
        return false;
    }
}

std::vector<std::string> boot_prefix() {
    return {
        "create_options",
        "prepare",
        "view_width",
        "view_height",
        "clear_net",
        "play_named",
        "scan_base",
        "snap_speed",
        "load_effect_art",
        "report_audio",
        "alloc_movie_player",
        "init_packets",
        "register_labels",
        "read_render_info",
        "load_defs_a",
        "load_defs_b",
        "load_defs_c",
        "start_unit_files",
        "create_ui",
        "compose_palette",
        "build_path",
        "load_palette",
        "reload_fonts",
        "replace_palette",
        "platform_object",
        "read_desktop",
        "load_bold",
        "forward_anims",
        "text_lock",
        "bind_ui",
        "load_cursors",
        "load_music",
        "platform_window",
        "cursor_token",
        "forward_sound_loader",
        "forward_sounds",
        "open_dialogue",
        "platform_object",
        "release_platform",
        "alloc_session",
        "mark_step",
        "prepare",
        "schedule",
        "lobby_names",
    };
}

void expect_calls(const std::vector<std::string>& got, std::vector<std::string> expect) {
    if (got != expect) {
        for (const std::string& name : got)
            std::printf("call %s\n", name.c_str());
    }
    OA_CHECK(got == expect);
}

void expect_opened(const BootCase& item) {
    OA_CHECK(item.probe.clear_value == 0);
    OA_CHECK(item.probe.named_value == 0);
    if (item.probe.report == nullptr) {
        OA_CHECK(item.probe.finish_value == 0);
        OA_CHECK(item.probe.finish_count == 1);
    } else {
        OA_CHECK(item.probe.finish_count == 0);
    }
    OA_CHECK(item.probe.schedule_value == 0);
    OA_CHECK(item.probe.scheduled == &ui_boot_scheduled_step);
    OA_CHECK(item.probe.mark == 254);
    OA_CHECK(item.probe.load_mode == 0);
    OA_CHECK(item.probe.palette_key == 7);
    OA_CHECK(item.probe.replace_origin == 0);
    OA_CHECK(item.probe.replace_count == 256);
    OA_CHECK(item.probe.palette != nullptr);
    OA_CHECK(item.probe.palette_reloaded == item.probe.palette);
    OA_CHECK(item.probe.palette_replaced == item.probe.palette);
    OA_CHECK(item.probe.bold_left == 0);
    OA_CHECK(item.probe.bold_top == 0);
    OA_CHECK(item.probe.bold_width == 800);
    OA_CHECK(item.probe.bold_height == 600);
    OA_CHECK(item.probe.cursor == 0x11111111u);
    OA_CHECK(item.probe.sound_loader == 0x22222222u);
    OA_CHECK(item.probe.anims != nullptr && std::strcmp(item.probe.anims, "anims\\") == 0);
    OA_CHECK(item.probe.sounds != nullptr && std::strcmp(item.probe.sounds, "sounds\\") == 0);
    OA_CHECK(
        item.probe.palette_dir != nullptr && std::strcmp(item.probe.palette_dir, "palettes") == 0
    );
    OA_CHECK(
        item.probe.palette_name != nullptr && std::strcmp(item.probe.palette_name, "guipal") == 0
    );
    OA_CHECK(
        item.probe.palette_kind != nullptr && std::strcmp(item.probe.palette_kind, "PAL") == 0
    );
    OA_CHECK(item.probe.base_dir == item.game->base_dir);
    OA_CHECK(item.probe.messages == &item.game->messages[0]);
    OA_CHECK(item.probe.speed_options == 0x76543210u);
    OA_CHECK(item.probe.platform_read == &item.probe.platform_token);
    OA_CHECK(item.probe.platform_released == &item.probe.platform_token);
    OA_CHECK(item.probe.lock_bound == &item.probe.lock_token);
    OA_CHECK(item.state.interface_object != nullptr);
    OA_CHECK(item.probe.created_ui == item.state.interface_object.get());
    OA_CHECK(item.probe.ui_bold == item.state.interface_object.get());
    OA_CHECK(item.probe.ui_reloaded == item.state.interface_object.get());
    OA_CHECK(item.game->restart == 0);
    OA_CHECK(item.game->movie_index == 0);
    OA_CHECK(item.game->mission_script == 0);
    OA_CHECK(item.game->movie_due == 0x12345678u);
    OA_CHECK(item.game->sea_level == 0x5a);
    OA_CHECK(item.game->input_block == 0x55u);
    OA_CHECK(item.state.input_bytes != nullptr);
    OA_CHECK(item.state.input_bytes[32] == 0);
    OA_CHECK(item.state.view_width == 640);
    OA_CHECK(item.state.saved_view_width == 640);
    OA_CHECK(item.state.view_height == 480);
    OA_CHECK(item.state.saved_view_height == 480);
    OA_CHECK(item.state.sea_mark == 0);
    OA_CHECK(item.state.movie_hold[0] == 0);
    OA_CHECK(item.state.movie_hold[1] == 0);
    OA_CHECK(item.state.movie_hold[2] == 0);
}

void check_paths() {
    const char* accepted[] = {
        "C:\\",        "C:\\foo",      "c:\\foo",
        "C:\\foo bar", "C:\\foo.txt",  "C:\\a-b",
        "C:\\a_b",     "C:\\foo\\bar", "C:\\.",
        "C:\\..",      "C:\\foo ",     "D:\\Maps\\x.kmp",
        "C:\\foo\\",   "C:\\A",        "C:\\9",
        "C:\\[",       "C:\\@",        "C:\\~",
        "C:\\`",       "C:\\{",        "C:\\ ",
        "C:\\0",       "C:\\a",        "C:\\z",
        "Z:\\foo",     "C:\\Z",        "A:\\",
        "a:\\",        "z:\\",         "C:\\ $%'-_@~`!(){}^#&+,;=[].",
    };
    for (const char* text : accepted)
        OA_CHECK(ui_accept_path_character(text));
    const char* refused[] = {
        "",
        "@:\\",
        "[:\\",
        "`:\\",
        "{:\\",
        "C:/foo",
        "foo",
        "AB:\\foo",
        "1:\\foo",
        "C:foo",
        "\\\\server\\share",
        "C:\\foo*",
        "C:\\foo?",
        "C:\\foo|bar",
        "C:\\foo\\\t",
        "C:\\\\",
        "C:\\foo:bar",
        "C:\\foo:bar\\",
        "C:\\/",
        "C:\\:",
    };
    for (const char* text : refused)
        OA_CHECK(!ui_accept_path_character(text));
    OA_CHECK(!ui_accept_path_character(nullptr));
    for (const AcceptPathCase& item : accept_path_cases) {
        const char* text = reinterpret_cast<const char*>(item.text_chars);
        OA_CHECK(ui_accept_path_character(text) == (item.result != 0));
    }
}

// Reference cases, generated: set zyqyztmxqt, 11 cases. Do not edit by hand.
enum EditPositionBuffer : int8_t { edit_position_edit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditPositionCase {
    EditPositionRef target{};
    int32_t requested{};
    int32_t edit_length{};
    int32_t edit_caret{};
    uint8_t edit_scroll{};
    int32_t edit_first{};
    int32_t edit_last{};
    /// Index into edit_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr EditPositionCase edit_position_cases[] = {
    {{edit_position_edit, 0}, -1, 5, 1, 0u, 1, 4, 0, 1},
    {{edit_position_edit, 0}, 0, 5, 1, 0u, 1, 4, 1, 1},
    {{edit_position_edit, 0}, 3, 5, 1, 0u, 1, 4, 2, 1},
    {{edit_position_edit, 0}, 5, 5, 1, 0u, 1, 4, 3, 1},
    {{edit_position_edit, 0}, 9, 5, 1, 0u, 1, 4, 4, 1},
    {{edit_position_edit, 0}, 1, 0, 2, 0u, 0, 0, 5, 1},
    {{edit_position_edit, 0}, 2, 10, 1, 1u, 2, 8, 6, 1},
    {{edit_position_edit, 0}, 4, 10, 1, 1u, 2, 8, 7, 1},
    {{edit_position_edit, 0}, 8, 10, 1, 1u, 2, 8, 8, 1},
    {{edit_position_edit, 0}, 2147483647, 10, 1, 0u, 0, 1, 9, 1},
    {{edit_position_edit, 0}, (-2147483647 - 1), 10, 1, 0u, 0, 1, 10, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditPositionChange edit_position_changes[] = {
    {edit_position_edit, 149, 0x00},
    {edit_position_edit, 149, 0x00},
    {edit_position_edit, 149, 0x03},
    {edit_position_edit, 149, 0x05},
    {edit_position_edit, 149, 0x05},
    {edit_position_edit, 149, 0x00},
    {edit_position_edit, 149, 0x02},
    {edit_position_edit, 149, 0x04},
    {edit_position_edit, 149, 0x08},
    {edit_position_edit, 149, 0x0a},
    {edit_position_edit, 149, 0x00},
};
// End of reference cases zyqyztmxqt.

void check_caret() {
    for (const auto& item : edit_position_cases) {
        oa::boneyards::SingleEdit field{};
        field.length = item.edit_length;
        field.caret = item.edit_caret;
        field.scroll = item.edit_scroll;
        field.first_visible = item.edit_first;
        field.last_visible = item.edit_last;
        oa::boneyards::single_edit_set_caret(&field, item.requested);

        // These short lines change only the low byte of the caret index.
        OA_CHECK(item.change_count == 1);
        const auto& change = edit_position_changes[item.first_change];
        OA_CHECK(change.buffer == item.target.buffer);
        OA_CHECK(change.offset == offsetof(oa::kingdoms::KingdomsSingleEdit, caret));
        OA_CHECK(field.caret == change.value);
        OA_CHECK(field.first_visible == item.edit_first);
        OA_CHECK(field.last_visible == item.edit_last);
        OA_CHECK(field.length == item.edit_length);
    }

    oa::boneyards::SingleEdit edit{};
    edit.length = 5;
    edit.scroll = 0;
    edit.first_visible = 1;
    edit.last_visible = 4;
    oa::boneyards::single_edit_set_caret(&edit, 3);
    OA_CHECK(edit.caret == 3);
    OA_CHECK(edit.first_visible == 1);
    OA_CHECK(edit.last_visible == 4);

    oa::boneyards::single_edit_set_caret(&edit, -1);
    OA_CHECK(edit.caret == 0);
    oa::boneyards::single_edit_set_caret(&edit, 9);
    OA_CHECK(edit.caret == 5);

    edit.length = 0;
    oa::boneyards::single_edit_set_caret(&edit, 1);
    OA_CHECK(edit.caret == 0);

    edit.length = 4;
    edit.scroll = 0;
    edit.first_visible = 0;
    edit.last_visible = 1;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 0);
    OA_CHECK(edit.last_visible == 1);

    edit.length = 10;
    edit.scroll = 1;
    edit.first_visible = 2;
    edit.last_visible = 8;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 2);
    OA_CHECK(edit.last_visible == 8);
}

void check_boot() {
    {
        BootCase item;
        prepare_case(item);
        OA_CHECK(boot_returns(item));
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("construct_menu");
        expect.push_back("choose_skirmish");
        expect.push_back("play_logo");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(std::strcmp(item.state.player_name, "ABCDEFGHIJKLMNOP") == 0);
        OA_CHECK(std::strcmp(item.state.listed_name, "Taros") == 0);
        OA_CHECK(item.game->send_enable == 0x80);
        OA_CHECK(item.state.join_word == 0x0100);
        OA_CHECK(item.probe.constructed != nullptr);
        OA_CHECK(item.probe.methods_at_construct == nullptr);
        OA_CHECK(item.probe.chosen == item.probe.constructed);
        OA_CHECK(item.probe.methods_at_choose == &main_menu_methods());
        OA_CHECK(
            item.probe.menu_file != nullptr &&
            std::strcmp(item.probe.menu_file, "MainMenu1.gui") == 0
        );
        OA_CHECK(item.probe.menu_flag == 0);
        OA_CHECK(item.probe.logo_player == item.input.movie_player);
        OA_CHECK(
            item.probe.logo_path != nullptr &&
            std::strcmp(item.probe.logo_path, "Movies\\logo.bik") == 0
        );
        OA_CHECK(item.state.main_menu != nullptr);
        OA_CHECK(item.state.battle_menu == nullptr);
        OA_CHECK(item.probe.battle_kind == -1);
    }
    {
        BootCase item;
        prepare_case(item);
        std::memset(item.state.player_name, 'Z', sizeof item.state.player_name);
        std::memset(item.state.listed_name, 'Z', sizeof item.state.listed_name);
        item.input.player_name = "";
        item.input.listed_name = nullptr;
        item.input.skip_logo = 1;
        OA_CHECK(boot_returns(item));
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("construct_menu");
        expect.push_back("choose_skirmish");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.state.player_name[0] == '\0');
        OA_CHECK(item.state.player_name[1] == 'Z');
        OA_CHECK(item.state.player_name[16] == 'Z');
        OA_CHECK(item.state.listed_name[0] == '\0');
        OA_CHECK(item.state.listed_name[1] == 'Z');
        OA_CHECK(item.probe.logo_path == nullptr);
    }
    {
        BootCase item;
        prepare_case(item);
        item.input.entered = 2;
        OA_CHECK(boot_returns(item));
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("open_hud");
        expect.push_back("clear_entered");
        expect.push_back("open_console");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.probe.hud_mission == 0x22222222u);
        OA_CHECK(item.probe.hud_anchor == &item.state.hud_anchor);
        OA_CHECK(item.probe.clear_entered == 0);
        OA_CHECK(item.state.main_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
        OA_CHECK(item.game->send_enable == 0x80);
    }
    {
        BootCase item;
        prepare_case(item);
        item.probe.lobby = 1;
        item.probe.explain = 0;
        OA_CHECK(!boot_returns(item));
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("explain_join");
        expect.push_back("report_join");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.game->send_enable == 0x81);
        OA_CHECK(item.state.join_word == 0x0101);
        OA_CHECK(item.probe.join[0] == 11u);
        OA_CHECK(item.probe.join[1] == 22u);
        OA_CHECK(item.probe.join[2] == 33u);
        OA_CHECK(item.probe.join[3] == 44u);
        OA_CHECK(item.probe.join[4] == 4u);
        OA_CHECK(item.probe.join[5] == 0u);
        OA_CHECK(
            item.probe.report != nullptr &&
            std::strcmp(item.probe.report, "Unable to join game") == 0
        );
        OA_CHECK(item.state.battle_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
    }
    {
        BootCase item;
        prepare_case(item);
        item.probe.lobby = 2;
        item.probe.explain = 1;
        OA_CHECK(boot_returns(item));
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("explain_join");
        expect.push_back("open_hud");
        expect.push_back("open_battle");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.game->send_enable == 0x81);
        OA_CHECK(item.state.join_word == 0x0101);
        OA_CHECK(item.probe.hud_anchor == &item.state.hud_anchor);
        OA_CHECK(item.probe.battle_kind == 3);
        OA_CHECK(item.probe.battle_flag == 0);
        OA_CHECK(item.state.battle_menu != nullptr);
        OA_CHECK(item.state.main_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
        OA_CHECK(item.probe.finish_count == 1);
    }
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* name) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[120];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_boot() {
    auto game = std::make_unique<KingdomsGame>();
    FrontendBootState state;
    FrontendBootInput input;
    FrontendBootHooks hooks;
    ui_boot_frontend(*game, state, input, hooks);
}

void abort_step() {
    ui_boot_scheduled_step();
}
#endif

} // namespace

void check_startup() {
    OA_CHECK(oa::kingdoms::ui::frontend::startup::not_implemented_routines().empty());
    check_paths();
    check_caret();
    check_boot();
#ifndef _WIN32
    expect_abort(abort_boot, "create the saved options");
    expect_abort(abort_step, "run the scheduled front-end step");
#endif
}
