// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match table built by the product's own registration still runs each
// stored body, and a command with none does nothing.
#include "oa/kingdoms/ui/console/startup.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;

uint32_t dispatch_named(CommandContext& state, const char* name) {
    CommandLine line{};
    console_tokenize_line(line, name);
    return console_dispatch_command(state, line, 0xffffffffu);
}

/// Mask of a body the match lists and the profile directives store.
/// A name with no body is 0. Unit commands are filled later by the battle.
uint32_t catalogue_mask(std::string_view name) {
    constexpr std::string_view options[] = {
        "Contour",
        "ScrollSpeed",
        "SwitchAlt",
        "GiveMana",
        "ShareManaLimit",
        "ShareManaPct",
        "Compression",
        "nameunit",
        "WackyWater",
        "kenny",
        "rendertarget",
        "rendermin"
    };
    constexpr std::string_view cheats[] = {
        "ATM",
        "Radar",
        "View",
        "LOS",
        "Mapping",
        "DoubleShot",
        "HalfShot",
        "NowISee",
        "MakePoster",
        "ManaMe"
    };
    constexpr std::string_view developers[] = {
        "DebugBreak",
        "Edge",
        "Film",
        "FilmSpeed",
        "Include",
        "MaxFPS",
        "Move",
        "PrintWeights",
        "Profile",
        "ProfileIgnore",
        "Senderror",
        "VetMul",
        "VetMax",
        "nounitcolorkey",
        "lockupdates",
        "stats"
    };
    for (const auto& item : options)
        if (item == name)
            return 1;
    for (const auto& item : cheats)
        if (item == name)
            return 2;
    for (const auto& item : developers)
        if (item == name)
            return 4;
    for (const auto& item : profile_names)
        if (item == name)
            return profile_class;
    return 0;
}

/// A command sees the desktop lent to it. The match forgets the desktop when
/// the loan ends, also when the command throws.
void check_lent_desktop(MatchCommands& commands) {
    auto& state = commands.state;
    ui::hud::Desktop desktop{state.game};
    static const ui::hud::Desktop* seen;
    seen = nullptr;
    commands.handlers.front() = [](CommandContext& active, const CommandLine&) {
        seen = active.desktop;
        throw std::runtime_error("command");
    };
    bool thrown = false;
    try {
        const CommandDesktop lent(state, desktop);
        (void)dispatch_named(state, commands.names.front());
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    OA_CHECK(thrown);
    OA_CHECK(seen == &desktop);
    OA_CHECK(state.desktop == nullptr);
    {
        const CommandDesktop lent(state, desktop);
        OA_CHECK(state.desktop == &desktop);
    }
    OA_CHECK(state.desktop == nullptr);
}

} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("command-dispatch");
    const oa::AssetStore store(root);
    KingdomsGame game{};
    oa::kingdoms::netgame::records::RecordSession session{game};
    MatchCommands commands{session};
    UnitKeys keys{};
    core_add_debug_vars(commands);
    register_unit_commands(commands.state.table, keys, store);
    core_register_startup_hooks(commands);

    auto& state = commands.state;
    auto& table = state.table;
    OA_CHECK(table.names.size() == 161);
    OA_CHECK(table.count == 161);

    ui::frontend::messages::VisualSettings visual{};
    ui::frontend::messages::InterfaceSettings interface_options{};
    state.visual = &visual;
    state.interface_options = &interface_options;
    state.hooks.apply = [](void*, ui::frontend::messages::InterfaceSettings&, int32_t, int32_t) {};
    state.hooks.open = [](void*, const char*) -> oa_ref32 { return 0; };
    state.hooks.selected = [](void*) -> std::span<KingdomsUnit* const> { return {}; };
    state.hooks.parse_mask = [](void*, UnitMask&, const char*) -> int32_t { return 0; };
    state.hooks.weight = [](void*, int32_t, const UnitMask&, float, int32_t) {};
    state.hooks.limit = [](void*, int32_t, const UnitMask&, int32_t, int32_t) {};
    state.plan_matches = 0;

    std::size_t with_body = 0;
    std::size_t without_body = 0;
    for (std::size_t index = 0; index < table.names.size(); ++index) {
        const char* name = table.names[index];
        OA_CHECK(name != nullptr);
        if (name == nullptr)
            continue;
        const uint32_t expect = catalogue_mask(name);
        const uint32_t result = dispatch_named(state, name);
        OA_CHECK(result == expect);
        if (expect == 0)
            ++without_body;
        else
            ++with_body;
    }
    OA_CHECK(with_body == 41);
    OA_CHECK(without_body == 120);
    OA_CHECK(state.contour_second != 0);
    OA_CHECK(state.plan_matches == 1);
    OA_CHECK(state.locked == 1);
    OA_CHECK(state.water == 1);

    const int32_t before = state.contour_second;
    OA_CHECK(dispatch_named(state, "UnitInfo") == 0);
    OA_CHECK(dispatch_named(state, "SaveGame") == 0);
    OA_CHECK(dispatch_named(state, "LoadGame") == 0);
    OA_CHECK(state.contour_second == before);
    check_lent_desktop(commands);

    std::filesystem::remove_all(root);
    return oa::test::check_exit_status();
}
