// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The calls one game adds for its brains, the package that has Classic's
// calls in that game, and the set-up stream such a seat draws again.
#include "oa/sim/brains/classic.hpp"
#include "oa/sim/brains/game_library.hpp"
#include "oa/sim/brains/seat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::sim::brains::GameCall;
using oa::sim::brains::GameCallFrame;
using oa::sim::brains::ToolSeat;
using oa::sim::brains::ToolSeatSpec;

constexpr uint32_t opening_stream = 4242;

/// What the test's calls keep.
struct Shelf {
    int64_t kept{};
    std::string name{};
    uint32_t drawn_bound{};
};

enum Code : int32_t { put, get, words, answer, never };

bool run(void* context, int32_t code, GameCallFrame& frame) {
    auto& shelf = *static_cast<Shelf*>(context);
    switch (code) {
    case put: {
        std::string_view name;
        if (!frame.integer(1, shelf.kept) || !frame.text(2, name))
            return false;
        shelf.name = name;
        return true;
    }
    case get:
        frame.give(shelf.kept);
        frame.give_text(shelf.name);
        frame.give_flag(frame.flag(1));
        frame.give_nothing();
        frame.give_number(0.5);
        return true;
    case words: {
        int32_t word = 0;
        double number = 0.0;
        if (!frame.word(1, word) || !frame.number(2, number))
            return false;
        frame.give_list(2);
        frame.add(word);
        frame.add(static_cast<int64_t>(number * 2.0));
        frame.give(frame.absent(3) ? 1 : 0);
        return true;
    }
    case answer:
        frame.give(42);
        return true;
    default:
        return frame.refuse("the shelf is closed");
    }
}

constexpr std::array<GameCall, 5> calls{{
    {"shelf", "put", put, run},
    {"shelf", "get", get, run},
    {"other", "words", words, run},
    {nullptr, "answer", answer, run},
    {"other", "never", never, run},
}};

uint32_t draw_seven(void* context, uint32_t bound) {
    static_cast<Shelf*>(context)->drawn_bound = bound;
    return 7;
}

const std::string script = R"(
local hooks = {}
function hooks.start()
    brain.interface(2)
end
function hooks.onTick(tick)
    if town.answer() ~= 42 then error("the library's own call") end
    town.shelf.put(9, "nine")
    local kept, name, flag, none, half = town.shelf.get(true)
    if kept ~= 9 or name ~= "nine" or flag ~= true or none ~= nil or half ~= 0.5 then
        error("results")
    end
    local list, absent = town.other.words(0x1FFFFFFFF, 1.5)
    if #list ~= 2 or list[1] ~= -1 or list[2] ~= 3 or absent ~= 1 then error("list") end
    local ok, reason = pcall(town.shelf.put, "nine", "nine")
    if ok or not reason:find("shelf.put: argument 1 must be an integer", 1, true) then
        error("a wrong argument: " .. tostring(reason))
    end
    ok, reason = pcall(town.shelf.put, 1)
    if ok or not reason:find("shelf.put: argument 2 must be a text", 1, true) then
        error("a missing argument: " .. tostring(reason))
    end
    ok, reason = pcall(town.other.never)
    if ok or not reason:find("other.never: the shelf is closed", 1, true) then
        error("a refusal: " .. tostring(reason))
    end
end
return hooks
)";

const std::string plain_script = R"(
local hooks = {}
function hooks.start()
    brain.interface(2)
end
function hooks.onTick(tick)
    if town ~= nil then error("a library nobody gave") end
    if brain.shared_random ~= nil or brain.setup_random ~= nil then error("Classic's calls") end
end
return hooks
)";

const std::string classic_script = R"(
local hooks = {}
local first, second
function hooks.start()
    brain.interface(2)
    if brain.setup_random(1) ~= 0 then error("a bound of one draws") end
    first = brain.setup_random(100)
    second = brain.setup_random(65536)
end
function hooks.onTick(tick)
    if brain.shared_random(30) ~= 7 then error("the shared stream") end
    town.shelf.put(first * 65536 + second, "drawn")
end
return hooks
)";

struct Package {
    std::vector<uint8_t> bytes{};
    oa::sim::brains::PackageFile file{};

    explicit Package(const std::string& text) : bytes(text.begin(), text.end()) {
        file = {"brain.lua", bytes};
    }
};

std::optional<ToolSeat>
open(Shelf& shelf, const Package& package, bool library, std::string_view fingerprint) {
    ToolSeatSpec spec;
    spec.spec.player = 0;
    spec.spec.id = "townsfolk";
    spec.spec.name = "Townsfolk";
    spec.spec.version = "1";
    spec.spec.entry = "brain.lua";
    spec.spec.level = "only";
    spec.spec.difficulty = 2;
    spec.spec.files = {&package.file, 1};
    spec.hooks.context = &shelf;
    spec.hooks.random = draw_seven;
    spec.setup_stream = opening_stream;
    if (library)
        spec.hooks.library = {"town", calls, &shelf, fingerprint};
    oa::data::script_host::ScriptError error;
    auto seat = ToolSeat::open(spec, error);
    if (!seat)
        std::cerr << "open: " << error.message << '\n';
    return seat;
}

bool plays(ToolSeat& seat) {
    oa::data::script_host::ScriptError error;
    if (seat.tick(1, error) == oa::sim::brains::ToolTurn::played)
        return true;
    std::cerr << "tick: " << error.message << '\n';
    return false;
}

void calls_reach_the_game() {
    Shelf shelf;
    const Package package(script);
    auto seat = open(shelf, package, true, {});
    OA_CHECK(seat.has_value());
    if (!seat)
        return;
    OA_CHECK(!seat->classic());
    OA_CHECK(plays(*seat));
    OA_CHECK(shelf.kept == 1);
    OA_CHECK(shelf.name == "nine");
}

void a_seat_without_a_library_has_no_global() {
    Shelf shelf;
    const Package package(plain_script);
    auto seat = open(shelf, package, false, {});
    OA_CHECK(seat.has_value() && plays(*seat));
}

void the_named_package_draws_the_set_up_again() {
    Shelf shelf;
    const Package package(classic_script);
    const auto print = oa::sim::brains::classic_fingerprint({&package.file, 1});
    auto seat = open(shelf, package, true, {print.data(), print.size() - 1});
    OA_CHECK(seat.has_value());
    if (!seat)
        return;
    OA_CHECK(seat->classic());
    OA_CHECK(plays(*seat));
    OA_CHECK(shelf.drawn_bound == 30);
    uint32_t stream = opening_stream;
    const int64_t first = oa::base::game_math::random_bounded(stream, 100);
    const int64_t second = oa::base::game_math::random_bounded(stream, 65536);
    OA_CHECK(shelf.kept == first * 65536 + second);
}

void another_package_has_none_of_it() {
    Shelf shelf;
    const Package package(classic_script);
    // The files are not the ones the fingerprint names.
    const Package other(script);
    const auto print = oa::sim::brains::classic_fingerprint({&other.file, 1});
    OA_CHECK(!open(shelf, package, true, {print.data(), print.size() - 1}).has_value());
}

} // namespace

int main() {
    calls_reach_the_game();
    a_seat_without_a_library_has_no_global();
    the_named_package_draws_the_set_up_again();
    another_package_has_none_of_it();
    return oa::test::check_exit_status();
}
