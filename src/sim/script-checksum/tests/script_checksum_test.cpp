// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script checksum on two record shapes. Neither shape is a unit record
// of either game: the fields sit at different offsets, and the records have
// different sizes. The lane values are the same bytes the lobby checksum
// already compares.
#include "oa/sim/script_checksum.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace {

namespace checksum = oa::sim::script_checksum;

// The name is the first field. The identity word follows it.
struct NarrowDefinition {
    char name[8]{};
    uint32_t word{};

    [[nodiscard]] std::string_view unit_name() const { return name; }

    [[nodiscard]] uint32_t identity() const { return word; }

    void store_identity(uint32_t value) { word = value; }
};

// A lead-in, then the identity word, then the name. Longer than the packed
// record, and neither field shares the packed record's offset.
struct WideDefinition {
    uint8_t lead[4]{};
    uint32_t word{};
    uint8_t gap[5]{};
    char name[12]{};
    uint8_t tail[4]{};

    [[nodiscard]] std::string_view unit_name() const { return name; }

    [[nodiscard]] uint32_t identity() const { return word; }

    void store_identity(uint32_t value) { word = value; }
};

static_assert(sizeof(NarrowDefinition) != sizeof(WideDefinition));
static_assert(sizeof(WideDefinition) > sizeof(NarrowDefinition));
static_assert(offsetof(NarrowDefinition, name) == 0);
static_assert(offsetof(NarrowDefinition, word) == 8);
static_assert(offsetof(WideDefinition, word) == 4);
static_assert(offsetof(WideDefinition, name) != 0);
static_assert(offsetof(WideDefinition, word) != 0);
static_assert(offsetof(NarrowDefinition, name) != offsetof(WideDefinition, name));
static_assert(offsetof(NarrowDefinition, word) != offsetof(WideDefinition, word));

struct Seen {
    char name[16]{};
    uint32_t version{};
    int calls{};
    bool present = true;
    const uint8_t* data = nullptr;
    std::size_t size{};

    [[nodiscard]] bool named(const char* text) const { return std::string_view(name) == text; }
};

void set_name(char* dest, std::size_t capacity, const char* text) {
    std::size_t index = 0;
    for (; text[index] != '\0' && index + 1 < capacity; ++index)
        dest[index] = text[index];
    dest[index] = '\0';
}

void paint(NarrowDefinition& definition) {
    set_name(definition.name, sizeof definition.name, "ARM");
}

void paint(WideDefinition& definition) {
    definition.lead[0] = 0x11;
    definition.lead[1] = 0x22;
    definition.lead[2] = 0x33;
    definition.lead[3] = 0x44;
    set_name(definition.name, sizeof definition.name, "ARM");
}

template <class Definition>
void fold_one(Definition& definition, uint32_t version, Seen& seen) {
    seen.calls = 0;
    seen.version = 0;
    seen.name[0] = '\0';
    checksum::fold_script_checksum(
        definition, version, [&](std::string_view unit, uint32_t script_version) {
            ++seen.calls;
            seen.version = script_version;
            std::size_t index = 0;
            for (; index < unit.size() && index + 1 < sizeof seen.name; ++index)
                seen.name[index] = unit[index];
            seen.name[index] = '\0';
            checksum::ScriptFile file;
            file.data = seen.data;
            file.size = seen.size;
            file.present = seen.present;
            return file;
        }
    );
}

void hash_lanes() {
    const uint8_t letter_a[] = {'A'};
    const uint8_t letters_ab[] = {'A', 'B'};
    const uint8_t zero_high[] = {0x00, 0xff};
    OA_CHECK(checksum::file_hash(std::span<const uint8_t>(letter_a, 1)) == 0x41414141u);
    OA_CHECK(checksum::file_hash(std::span<const uint8_t>(letters_ab, 2)) == 0x02840383u);
    OA_CHECK(checksum::file_hash(std::span<const uint8_t>(zero_high, 2)) == 0x00feffffu);
    OA_CHECK(checksum::file_hash(std::span<const uint8_t>{}) == 0u);
    const uint8_t one = 0x41;
    const auto over = static_cast<std::size_t>(std::numeric_limits<int32_t>::max()) + 1;
    OA_CHECK(checksum::file_hash(std::span<const uint8_t>(&one, over)) == 0u);
}

template <class Definition>
void check_shape() {
    const uint8_t letter_a[] = {'A'};
    const uint8_t letters_ab[] = {'A', 'B'};
    const uint8_t zero_high[] = {0x00, 0xff};

    Definition filled{};
    paint(filled);
    Seen seen;
    seen.data = letter_a;
    seen.size = 1;
    fold_one(filled, 4, seen);
    OA_CHECK(seen.calls == 1);
    OA_CHECK(seen.named("ARM"));
    OA_CHECK(seen.version == 4u);
    OA_CHECK(filled.identity() == 0x41414141u);

    Definition other{};
    paint(other);
    Seen again;
    again.data = letters_ab;
    again.size = 2;
    fold_one(other, 11, again);
    OA_CHECK(again.calls == 1);
    OA_CHECK(again.named("ARM"));
    OA_CHECK(again.version == 11u);
    OA_CHECK(other.identity() == 0x02840383u);

    Definition same_bytes{};
    paint(same_bytes);
    Seen third;
    third.data = letters_ab;
    third.size = 2;
    fold_one(same_bytes, 4, third);
    OA_CHECK(same_bytes.identity() == 0x02840383u);

    Definition kept{};
    paint(kept);
    kept.store_identity(7);
    Seen idle;
    idle.data = letter_a;
    idle.size = 1;
    fold_one(kept, 4, idle);
    OA_CHECK(idle.calls == 0);
    OA_CHECK(kept.identity() == 7u);

    Definition one{};
    paint(one);
    one.store_identity(1);
    Seen idle_one;
    idle_one.data = letter_a;
    idle_one.size = 1;
    fold_one(one, 4, idle_one);
    OA_CHECK(idle_one.calls == 0);
    OA_CHECK(one.identity() == 1u);

    Definition missing{};
    paint(missing);
    Seen absent;
    absent.present = false;
    absent.data = letter_a;
    absent.size = 1;
    fold_one(missing, 4, absent);
    OA_CHECK(absent.calls == 1);
    OA_CHECK(absent.named("ARM"));
    OA_CHECK(missing.identity() == 0u);

    Definition blank{};
    paint(blank);
    Seen empty;
    empty.present = true;
    empty.size = 0;
    fold_one(blank, 4, empty);
    OA_CHECK(empty.calls == 1);
    OA_CHECK(blank.identity() == 0u);

    Definition high{};
    paint(high);
    Seen bytes;
    bytes.data = zero_high;
    bytes.size = 2;
    fold_one(high, 4, bytes);
    OA_CHECK(high.identity() == 0x00feffffu);
}

void wide_lead_stays() {
    WideDefinition definition{};
    paint(definition);
    const uint8_t letter_a[] = {'A'};
    Seen seen;
    seen.data = letter_a;
    seen.size = 1;
    fold_one(definition, 4, seen);
    OA_CHECK(definition.lead[0] == 0x11);
    OA_CHECK(definition.lead[3] == 0x44);
    OA_CHECK(definition.identity() == 0x41414141u);
}

} // namespace

int main() {
    hash_lanes();
    check_shape<NarrowDefinition>();
    check_shape<WideDefinition>();
    wide_lead_stays();
    return oa::test::check_exit_status();
}
