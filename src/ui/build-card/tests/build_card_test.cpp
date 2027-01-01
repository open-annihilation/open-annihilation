// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The build picture's card: what it says, without a description too, a long description, a
// text without spaces, costs too wide for one line, the build time's words,
// and the place beside a column and above a row of pictures.
#include "oa/test/check.hpp"
#include "oa/ui/build_card.hpp"

#include <cstdio>
#include <string>

namespace {

namespace card = oa::ui::build_card;

/// Six pixels a byte, or a UTF-8 character: the bytes that continue one add nothing.
int32_t six_a_character(void*, std::string_view text) {
    int32_t width = 0;
    for (const char byte : text)
        if ((static_cast<unsigned char>(byte) & 0xc0u) != 0x80u)
            width += 6;
    return width;
}

constexpr card::Metrics metrics{nullptr, six_a_character, 10};
constexpr card::Cost costs[] = {{"Metal", 640}, {"Energy", 1200}};

card::Facts tower() {
    card::Facts facts;
    facts.name = "Defender";
    facts.description = "Missile Tower";
    facts.costs = costs;
    facts.time_label = "Build time";
    facts.build_seconds = 67;
    return facts;
}

void a_card_says_the_name_the_description_the_costs_and_the_time() {
    const auto laid = card::lay_out(tower(), metrics, 200);
    OA_CHECK(laid.texts.size() == 8);
    OA_CHECK(laid.texts[0].text == "Defender" && laid.texts[0].role == card::TextRole::name);
    OA_CHECK(laid.texts[2].text == "Metal" && laid.texts[2].role == card::TextRole::label);
    OA_CHECK(laid.texts[3].text == "640" && laid.texts[3].role == card::TextRole::first_cost);
    OA_CHECK(laid.texts[5].text == "1200" && laid.texts[5].role == card::TextRole::second_cost);
    OA_CHECK(laid.texts[2].y == laid.texts[5].y);
    OA_CHECK(laid.texts[1].text == "Missile Tower");
    OA_CHECK(laid.texts.back().text == "1:07");
    OA_CHECK(laid.rule > laid.texts[1].y && laid.rule < laid.texts[2].y);
    auto idle = tower();
    idle.build_seconds = 0;
    const auto timeless = card::lay_out(idle, metrics, 200);
    OA_CHECK(timeless.texts.back().role == card::TextRole::second_cost);
    OA_CHECK(timeless.height == laid.height - metrics.line_height);
    auto plain = tower();
    plain.description = {};
    const auto undescribed = card::lay_out(plain, metrics, 200);
    OA_CHECK(undescribed.texts[1].text == "Metal");
    OA_CHECK(undescribed.height == laid.height - metrics.line_height);
}

void long_texts_break_and_keep_the_width() {
    auto facts = tower();
    facts.description = "Builds the largest ships and the aircraft";
    // Twelve characters a line: three of these of three bytes each, no spaces.
    facts.name = "\xe5\xbb\xba\xe9\x80\xa0\xe5\xa1\x94\xe5\xbb\xba\xe9\x80\xa0\xe5\xa1\x94"
                 "\xe5\xbb\xba\xe9\x80\xa0\xe5\xa1\x94\xe5\xbb\xba\xe9\x80\xa0\xe5\xa1\x94"
                 "\xe5\xbb\xba";
    constexpr int32_t widest = 72 + 2 * card::padding;
    const auto laid = card::lay_out(facts, metrics, widest);
    OA_CHECK(laid.texts[0].text.size() == 36 && laid.texts[1].text == "\xe5\xbb\xba");
    OA_CHECK(laid.texts[2].text == "Builds the");
    OA_CHECK(laid.texts[3].text == "largest");
    // The costs take a line each, and nothing leaves the card.
    OA_CHECK(laid.width <= widest);
    for (const auto& text : laid.texts)
        OA_CHECK(
            text.x + six_a_character(nullptr, text.text) <= laid.width - card::padding &&
            text.y + metrics.line_height <= laid.height
        );
}

void the_time_is_minutes_and_seconds() {
    OA_CHECK(card::time_text(7) == "0:07");
    OA_CHECK(card::time_text(750) == "12:30");
    OA_CHECK(card::time_text(-1) == "0:00");
}

void the_card_stands_clear_of_the_picture() {
    // A column of pictures left of the battlefield, as in Total Annihilation.
    const card::Rect field{128, 32, 512, 416};
    const card::Rect column{0, 128, 128, 320};
    const auto beside = card::place(field, column, {0, 190, 64, 64}, 150, 60, 4, card::Side::right);
    OA_CHECK(beside && beside->x == 132 && beside->y == 190);
    // Low down the card moves up to stay inside the battlefield.
    const auto low = card::place(field, column, {0, 384, 64, 64}, 150, 90, 4, card::Side::right);
    OA_CHECK(low && low->y == 32 + 416 - 90);
    // A row of pictures at the battlefield's bottom, as in Kingdoms.
    const card::Rect kingdom{0, 0, 512, 432};
    const card::Rect row{0, 380, 512, 52};
    const auto over = card::place(kingdom, row, {448, 380, 64, 52}, 150, 60, 4, card::Side::above);
    OA_CHECK(over && over->x == 512 - 150 && over->y == 380 - 4 - 60);
    // A panel over the whole area leaves the picture's own sides.
    const auto inside =
        card::place(kingdom, kingdom, {0, 0, 64, 52}, 150, 60, 4, card::Side::above);
    OA_CHECK(inside && (inside->y >= 52 || inside->x >= 64));
    // No room anywhere: no card.
    OA_CHECK(!card::place(kingdom, kingdom, kingdom, 150, 60, 4, card::Side::above));
    OA_CHECK(!card::place(field, column, {0, 190, 64, 64}, 600, 60, 4, card::Side::right));
}

} // namespace

int main() {
    a_card_says_the_name_the_description_the_costs_and_the_time();
    long_texts_break_and_keep_the_width();
    the_time_is_minutes_and_seconds();
    the_card_stands_clear_of_the_picture();
    std::puts("ui-build-card-test: ok");
    return oa::test::check_exit_status();
}
