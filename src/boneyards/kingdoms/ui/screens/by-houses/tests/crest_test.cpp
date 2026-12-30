// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The number a house's crest is sent as and what each of the dialogue's
// shields shows, against recorded cases.

#include "crest.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

namespace houses = oa::boneyards::kingdoms_ui_screens_by_houses;
using oa::boneyards::kingdoms_crusades::Crest;
using oa::boneyards::kingdoms_crusades::crest_from_number;

void expect(bool condition, const char* name) {
    if (!condition)
        std::fprintf(stderr, "case: %s\n", name);
    OA_CHECK(condition);
}

/// Recorded: the number of five slider values.
void check_numbers() {
    const struct {
        const char* name;
        Crest crest;
        uint32_t number;
    } cases[] = {
        {"all first", {0, 0, 0, 0, 0, 0}, 0x0},
        {"icon only", {0, 43, 0, 0, 0, 0}, 0x2b},
        {"icon colour only", {0, 0, 14, 0, 0, 0}, 0xe00},
        {"shield only", {0, 0, 0, 2, 0, 0}, 0x2000},
        {"first shield colour only", {0, 0, 0, 0, 9, 0}, 0x900000},
        {"second shield colour only", {0, 0, 0, 0, 0, 5}, 0x5000000},
        {"every part", {0, 43, 10, 15, 3, 14}, 0xe30fa2b},
        {"past their bits", {0, 299, 26, 271, 19, 30}, 0xe30fa2b},
    };

    for (const auto& row : cases)
        expect(houses::pack_crest(row.crest) == row.number, row.name);
    // The Crusades take the number apart again.
    OA_CHECK(crest_from_number(0xe30fa2b) == (Crest{0, 43, 10, 15, 3, 14}));
}

/// Recorded: what the five shields show, the leftmost first.
void check_shields() {
    const struct {
        int32_t value;
        int32_t last;
        int32_t shown[5];
    } cases[] = {
        {0, 14, {12, 13, 14, 0, 1}},
        {1, 14, {11, 12, 13, 14, 0}},
        {7, 14, {5, 6, 7, 8, 9}},
        {13, 14, {14, 0, 1, 2, 3}},
        {14, 14, {13, 14, 0, 1, 2}},
        {0, 0, {-1, 0, 0, 0, 1}},
        {0, 1, {1, 0, 1, 0, 1}},
    };

    for (const auto& row : cases)
        for (int32_t shield = 0; shield < 5; ++shield) {
            const int32_t shown = houses::crest_shown(row.value, row.last, shield - 2);
            if (shown != row.shown[shield])
                std::fprintf(stderr, "%d of %d, shield %d\n", row.value, row.last, shield);
            OA_CHECK(shown == row.shown[shield]);
        }
}

} // namespace

int main() {
    check_numbers();
    check_shields();
    return oa::test::check_exit_status();
}
