// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The label table over a record it was not written against: the name sits
// between other fields, and those fields move with the name when the table
// sorts and inserts.
#include "oa/ui/label_table/table.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

namespace labels = oa::ui::label_table;

int g_failures = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

// Name is not the first field and not the last. lead, mark and token have
// to survive a sort, which they would not if the table moved a fixed set of
// fields of some other record.
struct WideLabel {
    uint32_t lead{};
    uint16_t mark{};
    uint8_t gap[3]{};
    const char* name{};
    uint32_t token{};
    uint8_t tail[9]{};
};

static_assert(offsetof(WideLabel, name) != 0);
static_assert(offsetof(WideLabel, token) > offsetof(WideLabel, name));
static_assert(sizeof(WideLabel) > offsetof(WideLabel, name) + sizeof(const char*));

constexpr uint32_t kCapacity = 24;

struct Table {
    WideLabel records[kCapacity]{};
    uint32_t count{};
};

void expect_ordered(const Table& table) {
    for (uint32_t i = 1; i < table.count; ++i) {
        CHECK(!labels::label_less(table.records[i], table.records[i - 1]));
        CHECK(table.records[i].token == table.records[i].lead + 1000);
        CHECK(table.records[i].mark == static_cast<uint16_t>(table.records[i].lead));
        CHECK(table.records[i].tail[0] == static_cast<uint8_t>(table.records[i].lead));
    }
}

void test_sort_keeps_the_other_fields() {
    static char names[20][8];
    Table table{};
    for (int i = 0; i < 20; ++i) {
        const int key = 19 - i;
        std::snprintf(names[i], sizeof names[i], "n%02d", key);
        WideLabel& record = table.records[i];
        record.lead = static_cast<uint32_t>(key);
        record.mark = static_cast<uint16_t>(key);
        record.name = names[i];
        record.token = static_cast<uint32_t>(key) + 1000;
        record.tail[0] = static_cast<uint8_t>(key);
        record.gap[0] = 0x5a;
    }
    table.count = 20;
    labels::labels_sort(table.records, table.records + table.count);
    CHECK(std::strcmp(table.records[0].name, "n00") == 0);
    CHECK(table.records[0].lead == 0);
    CHECK(table.records[0].token == 1000);
    CHECK(std::strcmp(table.records[19].name, "n19") == 0);
    CHECK(table.records[19].lead == 19);
    CHECK(table.records[19].gap[0] == 0x5a);
    expect_ordered(table);

    labels::labels_sort(table.records, table.records);
    CHECK(table.count == 20);
}

void test_insert_find_and_capacity() {
    static char names[][8] = {"zeta", "Alpha", "mid"};
    WideLabel block[3]{};
    for (int i = 0; i < 3; ++i) {
        block[i].lead = static_cast<uint32_t>(i + 1);
        block[i].mark = static_cast<uint16_t>(i + 1);
        block[i].name = names[i];
        block[i].token = static_cast<uint32_t>(i + 1) + 1000;
        block[i].tail[0] = static_cast<uint8_t>(i + 1);
    }
    Table table{};
    CHECK(labels::labels_insert(table.records, &table.count, 2, block, 2));
    CHECK(table.count == 2);
    CHECK(!labels::labels_insert(table.records, &table.count, 2, block + 2, 1));
    CHECK(table.count == 2);
    CHECK(std::strcmp(table.records[0].name, "Alpha") == 0);
    CHECK(table.records[0].lead == 2);
    CHECK(table.records[0].token == 1002);
    CHECK(std::strcmp(table.records[1].name, "zeta") == 0);
    CHECK(table.records[1].lead == 1);

    CHECK(labels::labels_find(table.records, table.count, "ALPHA") == 0);
    CHECK(labels::labels_find(table.records, table.count, "Zeta") == 1);
    CHECK(labels::labels_find(table.records, table.count, "missing") == 0);
    const WideLabel* zeta = labels::labels_entry(table.records, table.count, 1);
    CHECK(zeta != nullptr && zeta->token == 1001);
    CHECK(labels::labels_entry(table.records, table.count, 2) == nullptr);
    CHECK(!labels::label_less(block[1], block[1]));
    WideLabel same = block[1];
    same.name = "alpha";
    CHECK(!labels::label_less(block[1], same));
    CHECK(!labels::label_less(same, block[1]));
}

void test_clear_drops_the_count_only() {
    Table table{};
    table.count = 4;
    table.records[0].name = "kept";
    table.records[0].token = 77;
    labels::labels_clear<WideLabel>(&table.count);
    CHECK(table.count == 0);
    CHECK(table.records[0].token == 77);
    CHECK(std::strcmp(table.records[0].name, "kept") == 0);
    CHECK(labels::labels_find(table.records, table.count, "kept") == 0);

    WideLabel again{};
    again.lead = 9;
    again.mark = 9;
    again.name = "kept";
    again.token = 1009;
    again.tail[0] = 9;
    WideLabel second{};
    second.lead = 3;
    second.mark = 3;
    second.name = "after";
    second.token = 1003;
    second.tail[0] = 3;
    WideLabel block[2] = {again, second};
    CHECK(labels::labels_insert(table.records, &table.count, kCapacity, block, 2));
    CHECK(table.count == 2);
    CHECK(labels::labels_find(table.records, table.count, "after") == 0);
    CHECK(table.records[0].token == 1003);
    CHECK(labels::labels_find(table.records, table.count, "KEPT") == 1);
    CHECK(table.records[1].lead == 9);
}

} // namespace

int main() {
    test_sort_keeps_the_other_fields();
    test_insert_find_and_capacity();
    test_clear_drops_the_count_only();
    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("label table: all checks passed");
    return 0;
}
