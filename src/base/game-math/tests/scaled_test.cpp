// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scaled table sine and cosine, and the rounded plane rotation, over the
// values themselves and over two records whose fields sit at different offsets.
#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>

namespace {

namespace gm = oa::base::game_math;

void check(
    bool passed,
    const char* expression,
    std::source_location location = std::source_location::current()
) {
    if (!passed)
        throw std::runtime_error(
            std::string{location.file_name()} + ":" + std::to_string(location.line()) + ": " +
            expression
        );
}

/// A packed heading, magnitude and coordinate pair.
struct Packed {
    uint16_t heading{};
    uint16_t spare{};
    int32_t magnitude{};
    int32_t x{};
    int32_t z{};
};

/// The same fields in another order, with gaps, so the stride and every
/// offset differ from Packed.
struct Spread {
    int32_t magnitude{};
    uint8_t before_z[12]{};
    int32_t z{};
    uint8_t before_heading[8]{};
    uint16_t heading{};
    uint16_t spare{};
    uint8_t before_x[16]{};
    int32_t x{};
};

void check_axes() {
    constexpr int32_t full = 65536;
    check(gm::sine_scaled(0, full) == 0, "sine of 0");
    check(gm::cosine_scaled(0, full) == full, "cosine of 0");
    check(gm::sine_scaled(0x2000, full) == 46344, "sine of an eighth turn");
    check(gm::cosine_scaled(0x2000, full) == 46344, "cosine of an eighth turn");
    check(gm::sine_scaled(0x4000, full) == full, "sine of a quarter turn");
    check(gm::cosine_scaled(0x4000, full) == 0, "cosine of a quarter turn");
    check(gm::sine_scaled(0x8000, full) == 0, "sine of a half turn");
    check(gm::cosine_scaled(0x8000, full) == -full, "cosine of a half turn");
    check(gm::sine_scaled(0xC000, full) == -full, "sine of three quarters");
    check(gm::cosine_scaled(0xC000, full) == 0, "cosine of three quarters");
    check(gm::sine_scaled(0x1234, full) == 28024, "sine of 0x1234");
    check(gm::sine_scaled(0x1234, -80000) == -34209, "negative magnitude");
    check(gm::cosine_scaled(0x1234, -80000) == -72314, "cosine of a negative magnitude");
    check(gm::cosine_scaled(0xFFFF, -80000) == -80000, "cosine at the last heading");
}

void check_rotation(int16_t angle, int32_t x, int32_t z, int32_t expected_x, int32_t expected_z) {
    int32_t rotated_x = x;
    int32_t rotated_z = z;
    gm::rotate_xz(angle, &rotated_x, &rotated_z);
    check(rotated_x == expected_x && rotated_z == expected_z, "rotated pair");
}

/// Holds a rotation to rotate_pair followed by rounding to the nearest integer.
void check_nearest(int16_t angle, int32_t x, int32_t z) {
    int32_t rotated_x = x;
    int32_t rotated_z = z;
    gm::rotate_xz(angle, &rotated_x, &rotated_z);
    const gm::RotatedPair pair = gm::rotate_pair(x, z, angle);
    check(rotated_x == static_cast<int32_t>(std::nearbyint(pair.first)), "nearest x");
    check(rotated_z == static_cast<int32_t>(std::nearbyint(pair.second)), "nearest z");
}

/// Applies the shared functions to one record and compares them with the
/// value calls on the same fields.
template <class Record>
void check_record(uint16_t heading, int32_t magnitude, int32_t x, int32_t z, int16_t angle) {
    Record record;
    record.heading = heading;
    record.magnitude = magnitude;
    record.x = x;
    record.z = z;
    const int32_t sine = gm::sine_scaled(record, &Record::heading, &Record::magnitude);
    const int32_t cosine = gm::cosine_scaled(record, &Record::heading, &Record::magnitude);
    check(sine == gm::sine_scaled(heading, magnitude), "record sine");
    check(cosine == gm::cosine_scaled(heading, magnitude), "record cosine");
    gm::rotate_xz(angle, record, &Record::x, &Record::z);
    int32_t expected_x = x;
    int32_t expected_z = z;
    gm::rotate_xz(angle, &expected_x, &expected_z);
    check(record.x == expected_x && record.z == expected_z, "record rotation");
    check(record.heading == heading && record.magnitude == magnitude, "other members stay");
}

} // namespace

int main() {
    try {
        static_assert(sizeof(Packed) != sizeof(Spread));
        static_assert(offsetof(Packed, heading) != offsetof(Spread, heading));
        static_assert(offsetof(Packed, magnitude) != offsetof(Spread, magnitude));
        static_assert(offsetof(Packed, x) != offsetof(Spread, x));
        static_assert(offsetof(Packed, z) != offsetof(Spread, z));
        check_axes();
        check_rotation(0x4000, 1000, 0, 0, 1000);
        check_rotation(0, 0, 1000, 0, 1000);
        check_rotation(-0x4000, 1000, 0, 0, -1000);
        check_nearest(0x1234, 400, -250);
        check_nearest(-0x1555, -20, 900);
        check_record<Packed>(0x1234, -80000, 400, -250, 0x1234);
        check_record<Spread>(0x1234, -80000, 400, -250, 0x1234);
        check_record<Packed>(0, 65536, 1000, 0, 0);
        check_record<Spread>(0xC000, 65536, -40, 80, -0x4000);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
