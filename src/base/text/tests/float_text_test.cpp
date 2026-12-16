// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// float_text against the text std::to_chars(first, last, value,
// std::chars_format::general) writes for the same floats on a C library that
// has it: zeros, the smallest and largest floats, powers of two and of ten,
// spellings that need nine digits, the fixed and scientific ranges' edges,
// and a spread of others.

#include "oa/base/text/float_text.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>

namespace {

using oa::base::text::float_text;
using oa::base::text::float_text_length;

/// One float, by its bits, and the text std::to_chars writes for it.
struct Spelling {
    uint32_t bits{};
    const char* text{};
};

constexpr Spelling spellings[] = {
    {0x00000000U, "0"},
    {0x80000000U, "-0"},
    {0x3f800000U, "1"},
    {0xbf800000U, "-1"},
    {0x00000001U, "1e-45"},
    {0x80000001U, "-1e-45"},
    {0x00000002U, "3e-45"},
    {0x007fffffU, "1.1754942e-38"},
    {0x00800000U, "1.1754944e-38"},
    {0x00800001U, "1.1754945e-38"},
    {0x7f7fffffU, "3.4028235e+38"},
    {0xff7fffffU, "-3.4028235e+38"},
    {0x7f000000U, "1.7014118e+38"},
    {0x3dcccccdU, "0.1"},
    {0x3e4ccccdU, "0.2"},
    {0x40490fdbU, "3.1415927"},
    {0x402df854U, "2.7182817"},
    {0x47f12000U, "123456"},
    {0x49742400U, "1e+06"},
    {0x4974247fU, "1.00000794e+06"},
    {0x497423ffU, "999999.94"},
    {0x4b800000U, "1.6777216e+07"},
    {0x4b000000U, "8.388608e+06"},
    {0x4c000000U, "3.3554432e+07"},
    {0x38d1b717U, "0.0001"},
    {0x38d1b718U, "0.000100000005"},
    {0x3727c5acU, "1e-05"},
    {0x37c9539cU, "2.4e-05"},
    {0x3c23d70aU, "0.01"},
    {0x60ad78ecU, "1e+20"},
    {0x501502f9U, "1e+10"},
    {0x5f800000U, "1.8446744e+19"},
    {0x5e800000U, "4.611686e+18"},
    {0x4f000000U, "2.1474836e+09"},
    {0x2f800000U, "2.3283064e-10"},
    {0x4cbebc20U, "1e+08"},
    {0x4e6e6b28U, "1e+09"},
    {0x497fffffU, "1.04857594e+06"},
    {0x49742401U, "1.00000006e+06"},
    {0x40200000U, "2.5"},
    {0x3ec00000U, "0.375"},
    {0x3fc00000U, "1.5"},
    {0x41200000U, "10"},
    {0x42c80000U, "100"},
    {0x447a0000U, "1000"},
    {0x3f7fffffU, "0.99999994"},
    {0x3f800001U, "1.0000001"},
    {0x3effffffU, "0.49999997"},
    {0x4b7fffffU, "1.6777215e+07"},
    {0x4cffffffU, "1.3421772e+08"},
    {0x1e3ce508U, "1e-20"},
    {0x0da24260U, "1e-30"},
    {0x7e967699U, "1e+38"},
    {0x3a83126fU, "0.001"},
    {0x3b03126fU, "0.002"},
    {0x4479ffffU, "999.99994"},
    {0x447a0001U, "1000.00006"},
    {0x461c3ffeU, "9999.998"},
    {0x461c4000U, "10000"},
    {0x37fc25e0U, "3.0058378e-05"},
    {0x49181503U, "622928.2"},
    {0x0376ce30U, "7.2529594e-37"},
    {0xc918eaf2U, "-626351.1"},
    {0x186a8f06U, "3.0316e-24"},
    {0xd1c26f12U, "-1.0438589e+11"},
    {0x74866b41U, "8.519814e+31"},
    {0x6a932e94U, "8.896603e+25"},
    {0xc2336820U, "-44.851685"},
    {0x3af83fc9U, "0.0018939908"},
    {0x24cf9ed5U, "9.004101e-17"},
    {0x476a5419U, "59988.098"},
    {0x6a0c66feU, "4.2433995e+25"},
    {0x83cf2c60U, "-1.21765545e-36"},
    {0xe6296117U, "-1.9996773e+23"},
    {0x6e9d4bebU, "2.4340463e+28"},
    {0x0d90b12cU, "8.917338e-31"},
    {0x3506d552U, "5.022931e-07"},
    {0x4885e043U, "274178.1"},
    {0x702ceec7U, "2.1408034e+29"},
    {0xb3f9eb74U, "-1.1637795e-07"},
    {0xf6becf7cU, "-1.9350482e+33"},
    {0x2e5f1e5aU, "5.0731287e-11"},
    {0x47bcf435U, "96744.414"},
    {0x81443845U, "-3.6039886e-38"},
    {0x6da48c58U, "6.365651e+27"},
    {0x90c2a124U, "-7.6767784e-29"},
    {0x5a1944a7U, "1.0785289e+16"},
    {0x0660f8aaU, "4.2312407e-35"},
    {0x6e9ab834U, "2.394169e+28"},
    {0x1e1b514cU, "8.2224435e-21"},
    {0xd3c72bc6U, "-1.7108658e+12"},
    {0x4af8c61bU, "8.1518215e+06"},
    {0x599d6a33U, "5.5385423e+15"},
    {0x6b67105bU, "2.793391e+26"},
    {0x85d6943aU, "-2.0178913e-35"},
    {0xa49885c9U, "-6.614613e-17"},
    {0x3a24f0a8U, "0.0006291964"},
    {0x145f536aU, "1.1275073e-26"},
    {0x49b0b894U, "1.4476985e+06"},
};

/// The text float_text writes for a float.
///
/// @param value the number
/// @return the characters
std::string_view written(float value) {
    static char buffer[float_text_length + 1];
    const char* end = float_text(buffer, value);
    return {buffer, static_cast<std::size_t>(end - buffer)};
}

void matches_to_chars() {
    for (const Spelling& spelling : spellings) {
        const std::string_view text = written(std::bit_cast<float>(spelling.bits));
        if (text != spelling.text)
            std::fprintf(
                stderr,
                "float %08x: wrote %.*s, not %s\n",
                static_cast<unsigned>(spelling.bits),
                static_cast<int>(text.size()),
                text.data(),
                spelling.text
            );
        OA_CHECK(text == spelling.text);
        OA_CHECK(text.size() <= float_text_length);
    }
}

void words_for_infinities_and_nans() {
    OA_CHECK(written(std::numeric_limits<float>::infinity()) == "inf");
    OA_CHECK(written(-std::numeric_limits<float>::infinity()) == "-inf");
    OA_CHECK(written(std::bit_cast<float>(0x7fc00000U)) == "nan");
    OA_CHECK(written(std::bit_cast<float>(0xffc00000U)) == "-nan");
}

/// The longest texts fit float_text_length.
void longest_fit() {
    OA_CHECK(written(std::bit_cast<float>(0xc9742401U)) == "-1.00000006e+06");
    OA_CHECK(written(std::bit_cast<float>(0xb8d1b718U)) == "-0.000100000005");
    OA_CHECK(written(std::bit_cast<float>(0xb8d1b718U)).size() == float_text_length);
}

/// float_text is constexpr, so a constant can be spelled while compiling.
constexpr bool spelled_while_compiling() {
    char buffer[float_text_length]{};
    const char* end = float_text(buffer, 0.375F);
    return end - buffer == 5 && buffer[0] == '0' && buffer[1] == '.' && buffer[4] == '5';
}

static_assert(spelled_while_compiling());

} // namespace

int main() {
    matches_to_chars();
    words_for_infinities_and_nans();
    longest_fit();
    return oa::test::check_exit_status();
}
