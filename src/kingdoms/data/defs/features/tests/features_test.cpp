// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature definitions: defaults, flags, wrecks, reused pictures, and twenty
// records from an installed game.
#include "oa/kingdoms/data/defs_features.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

namespace features = oa::kingdoms::data::defs_features;
namespace sides = oa::kingdoms::data::defs_sides;

using features::FeatureFile;
using features::FeatureHost;
using features::FeatureSources;
using features::FeatureTable;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsSide;

constexpr uint16_t kNone = OA_KINGDOMS_NO_FEATURE;

// Bits 0 through 18 are the feature flags. Anything above them stays clear.
constexpr uint32_t kDefinedFlags =
    OA_KINGDOMS_FEATURE_PICTURE | OA_KINGDOMS_FEATURE_ANIMATING | OA_KINGDOMS_FEATURE_ANIM_TRANS |
    OA_KINGDOMS_FEATURE_SHAD_TRANS | OA_KINGDOMS_FEATURE_FLAMABLE | OA_KINGDOMS_FEATURE_BLOCKING |
    OA_KINGDOMS_FEATURE_RECLAIMABLE | OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE |
    OA_KINGDOMS_FEATURE_INDESTRUCTIBLE | OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO |
    OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY | OA_KINGDOMS_FEATURE_RESURRECTABLE |
    OA_KINGDOMS_FEATURE_ANIMATABLE | OA_KINGDOMS_FEATURE_NO_SHADOW | OA_KINGDOMS_FEATURE_BUILDING |
    OA_KINGDOMS_FEATURE_STONE | OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION |
    OA_KINGDOMS_FEATURE_DECAYS | OA_KINGDOMS_FEATURE_FROZEN;

bool same_text(const char* left, const char* right) {
    return std::strcmp(left, right) == 0;
}

FeatureTable load_one(const char* text, const FeatureSources* sources = nullptr) {
    FeatureTable table;
    OA_CHECK(
        features::load_text(
            text, static_cast<uint32_t>(std::strlen(text)), &table, sources, nullptr
        )
    );
    return table;
}

const KingdomsFeature& only(const FeatureTable& table) {
    OA_CHECK(table.features.size() == 1);
    OA_CHECK(table.text.size() == 1);
    return table.features[0];
}

void empty_section_starts_clear() {
    const FeatureTable table = load_one("[Rock]{\n}\n");
    const KingdomsFeature& feature = only(table);
    OA_CHECK(same_text(feature.name, "Rock"));
    OA_CHECK(feature.description[0] == '\0');
    OA_CHECK(feature.footprint_x == 0 && feature.footprint_z == 0);
    OA_CHECK(feature.height == 0 && feature.damage == 0 && feature.spread_chance == 0);
    OA_CHECK(feature.energy == 0.0f && feature.sacred_site == 0.0f);
    OA_CHECK(feature.damage_category == 0);
    OA_CHECK(feature.sound_class == -1);
    OA_CHECK(feature.sound_delay == 0 && feature.sound_variance == 0);
    OA_CHECK(feature.gaf == 0 && feature.model == 0 && feature.burn_weapon == 0);
    OA_CHECK(feature.dead_feature == kNone && feature.burnt_feature == kNone);
    OA_CHECK(feature.spark_time == 0 && feature.decompose_time == 0);
    OA_CHECK(feature.unwritten[0] == 0 && feature.unwritten[1] == 0);
    OA_CHECK(feature.animation_cursor.block_after_repeat[0] == 0);
    OA_CHECK(feature.shadow_cursor.block_after_repeat[2] == 0);
    const uint32_t flags = OA_KINGDOMS_FEATURE_PICTURE | OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE |
                           OA_KINGDOMS_FEATURE_DECAYS;
    OA_CHECK(feature.flags == flags);
    OA_CHECK((table.text[0].present & features::key_damage_category) == 0);
    OA_CHECK((table.text[0].present & features::key_sound_class) == 0);
    OA_CHECK(features::find(&table, "rock") == 0);
    OA_CHECK(features::find(&table, "missing") == kNone);
    OA_CHECK(features::find(nullptr, "rock") == kNone);
}

void flags_keep_the_low_bit_and_the_low_bytes() {
    const char text[] = "[Wide]{\n"
                        "footprintx=65537; footprintz=-1; height=257; damage=65537;\n"
                        "spreadchance=257; energy=250; sacredsite=1.5;\n"
                        "blocking=2; reclaimable=3; animating=1; isstone=1;\n"
                        "RandomOrientation=1; isfrozen=1; autoreclaimable=0;\n"
                        "indestructible=0; sparktime=5; decomposetime=30;\n"
                        "}\n";
    const FeatureTable table = load_one(text);
    const KingdomsFeature& feature = only(table);
    OA_CHECK(feature.footprint_x == 1);
    OA_CHECK(feature.footprint_z == 0xffff);
    OA_CHECK(feature.height == 1);
    OA_CHECK(feature.damage == 1);
    OA_CHECK(feature.spread_chance == 1);
    OA_CHECK(feature.energy == 250.0f);
    OA_CHECK(feature.sacred_site == 1.5f);
    OA_CHECK(feature.spark_time == 150);
    OA_CHECK(feature.decompose_time == 900);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_RECLAIMABLE) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_ANIMATING) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_STONE) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_FROZEN) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE) == 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) == 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_DECAYS) != 0);
    OA_CHECK((feature.flags & ~kDefinedFlags) == 0);
}

void damage_category_hash_and_sound_delay() {
    const char* classes[] = {"Wind", "Jungle"};
    FeatureSources sources;
    sources.sound_classes = classes;
    sources.sound_class_count = 2;
    const char text[] = "[Tree]{\n"
                        "DamageCategory=TREE;\n"
                        "SoundClass=jungle; SoundDelay=2; SoundVariance=1.5;\n"
                        "}\n"
                        "[Quiet]{\n"
                        "DamageCategory=;\n"
                        "SoundClass=jungle; SoundVariance=1;\n"
                        "}\n"
                        "[Unknown]{\n"
                        "SoundClass=nope; SoundDelay=5; SoundVariance=2;\n"
                        "}\n"
                        "[Plain]{\n"
                        "SoundDelay=5;\n"
                        "}\n"
                        "[Short]{\n"
                        "SoundClass=jungle; SoundDelay=0; SoundVariance=1;\n"
                        "}\n";
    FeatureTable table;
    OA_CHECK(features::load_text(text, sizeof text - 1, &table, &sources, nullptr));
    OA_CHECK(table.features.size() == 5);
    OA_CHECK(table.features[0].damage_category == 0x08b406b0u);
    OA_CHECK(same_text(table.text[0].damage_category, "TREE"));
    OA_CHECK(table.features[0].sound_class == 1);
    OA_CHECK(table.features[0].sound_delay == 60);
    OA_CHECK(table.features[0].sound_variance == 45);
    OA_CHECK(table.features[1].damage_category == 0);
    OA_CHECK((table.text[1].present & features::key_damage_category) != 0);
    OA_CHECK(table.features[1].sound_class == -1);
    OA_CHECK(table.features[1].sound_delay == -30);
    OA_CHECK(table.features[1].sound_variance == 30);
    OA_CHECK(table.features[2].sound_class == -1);
    OA_CHECK(table.features[2].sound_delay == 0 && table.features[2].sound_variance == 0);
    OA_CHECK(table.features[3].sound_class == -1);
    OA_CHECK(table.features[3].sound_delay == 0 && table.features[3].sound_variance == 0);
    OA_CHECK((table.text[3].present & features::key_sound_class) == 0);
    OA_CHECK(table.features[4].sound_class == -1);
    OA_CHECK(table.features[4].sound_variance == 30);
}

void wrecks_link_and_rot_stops_at_a_permanent_blocker() {
    const char text[] = "[A]{ blocking=1; featuredead=B; featureburnt=C; }\n"
                        "[B]{ indestructible=1; blocking=1; }\n"
                        "[C]{ indestructible=1; blocking=0; featuredead=B; }\n"
                        "[Loop]{ blocking=1; featuredead=Loop; }\n"
                        "[Keep]{ blocking=1; featuredead=Gone; }\n"
                        "[Same]{ damage=1; }\n"
                        "[Same]{ damage=2; }\n";
    const FeatureTable table = load_one(text);
    OA_CHECK(table.features.size() == 6);
    OA_CHECK(same_text(table.features[0].name, "A"));
    OA_CHECK(table.features[0].dead_feature == features::find(&table, "B"));
    OA_CHECK(table.features[0].burnt_feature == features::find(&table, "C"));
    OA_CHECK((table.features[0].flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    OA_CHECK((table.features[1].flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    OA_CHECK((table.features[2].flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    OA_CHECK(table.features[2].dead_feature == features::find(&table, "B"));
    const uint16_t loop = features::find(&table, "Loop");
    OA_CHECK(table.features[loop].dead_feature == loop);
    OA_CHECK((table.features[loop].flags & OA_KINGDOMS_FEATURE_DECAYS) != 0);
    const uint16_t keep = features::find(&table, "Keep");
    OA_CHECK(table.features[keep].dead_feature == kNone);
    OA_CHECK((table.text[keep].present & features::key_dead) != 0);
    OA_CHECK(same_text(table.text[keep].dead, "Gone"));
    OA_CHECK((table.features[keep].flags & OA_KINGDOMS_FEATURE_DECAYS) != 0);
    OA_CHECK(table.features[features::find(&table, "Same")].damage == 1);

    const char* names[] = {"Same", "same"};
    FeatureTable repeated;
    const FeatureFile file{text, static_cast<uint32_t>(std::strlen(text))};
    OA_CHECK(
        features::load_names(
            std::span<const FeatureFile>(&file, 1), names, &repeated, nullptr, nullptr
        )
    );
    OA_CHECK(repeated.features.size() == 2);
    OA_CHECK(same_text(repeated.features[0].name, "Same"));
    OA_CHECK(same_text(repeated.features[1].name, "same"));
    OA_CHECK(repeated.features[0].damage == 1 && repeated.features[1].damage == 1);
    OA_CHECK(features::find(&repeated, "SAME") == 0);
}

void picture_reuse_and_a_long_name() {
    const char text[] = "[First]{ filename=StonePictureName; seqname=grow; seqnameshad=; }\n"
                        "[Second]{ filename=StonePictureName; seqname=grow; }\n"
                        "[Third]{ filename=REUSE; seqname=other; }\n"
                        "[Wide]{ filename=ABCDEFGHIJKLMNOPQRST; }\n"
                        "[After]{ filename=ABCDEFGHIJKLMNOPZZ; }\n"
                        "[Blank]{ filename=; }\n"
                        "[Model]{ object=monolith; seqname=ignored; animating=1; }\n";
    const FeatureTable table = load_one(text);
    OA_CHECK(std::memcmp(table.features[0].filename, "StonePictureName", 16) == 0);
    OA_CHECK(std::memcmp(table.features[1].filename, "REUSE", 6) == 0);
    OA_CHECK(table.features[1].filename[6] == '\0');
    OA_CHECK(same_text(table.text[1].filename, "StonePictureName"));
    OA_CHECK((table.text[0].present & features::key_shadow) != 0);
    OA_CHECK(table.text[0].shadow[0] == '\0');
    OA_CHECK(std::memcmp(table.features[2].filename, "REUSE", 6) == 0);
    OA_CHECK(std::memcmp(table.features[3].filename, "ABCDEFGHIJKLMNOP", 16) == 0);
    OA_CHECK(table.features[3].filename[15] == 'P');
    OA_CHECK(std::memcmp(table.features[4].filename, "REUSE", 6) == 0);
    OA_CHECK(table.features[5].filename[0] == '\0');
    OA_CHECK((table.features[6].flags & OA_KINGDOMS_FEATURE_PICTURE) == 0);
    OA_CHECK((table.text[6].present & features::key_sequence) == 0);
    OA_CHECK(table.features[6].seq_name == 0);
    OA_CHECK(same_text(table.text[6].object, "monolith"));

    char requested[129];
    std::memset(requested, 'N', 128);
    requested[128] = '\0';
    const std::string spelled =
        std::string("[") + requested +
        "]{ damage=4; "
        "description=012345678901234567890123456789012345678901234567890123456789; }\n";
    oa::formats::tdf::OwnedDocument document;
    OA_CHECK(document.parse(spelled, nullptr));
    FeatureTable one;
    const uint16_t index = features::load_feature(&one, document.get(), requested, nullptr);
    OA_CHECK(index == 0);
    OA_CHECK(one.features[0].name[127] == 'N');
    OA_CHECK(one.features[0].damage == 4);
    const char cleared[] = "[Stone]{ object=pillar; }\n"
                           "[Empty]{ filename=; }\n";
    const FeatureTable cleared_names = load_one(cleared);
    OA_CHECK(std::memcmp(cleared_names.features[1].filename, "REUSE", 6) == 0);
    OA_CHECK(one.features[0].description[47] == '\0');
    OA_CHECK(
        std::memcmp(
            one.features[0].description, "01234567890123456789012345678901234567890123456", 47
        ) == 0
    );
    OA_CHECK(one.features[0].dead_feature == kNone);
    const char tree_text[] = "[Tree]{ damage=9; }\n";
    oa::formats::tdf::OwnedDocument tree;
    OA_CHECK(tree.parse(tree_text, nullptr));
    FeatureTable cased;
    OA_CHECK(features::load_feature(&cased, tree.get(), "tReE", nullptr) == 0);
    OA_CHECK(same_text(cased.features[0].name, "tReE"));
    OA_CHECK(cased.features[0].damage == 9);
}

void object_side_is_the_last_prefix_match() {
    KingdomsSide sides_in[2]{};
    std::memcpy(sides_in[0].nameprefix, "ARA", 3);
    sides_in[0].palette = 11;
    sides_in[0].stone = 12;
    sides_in[0].frozen = 13;
    std::memcpy(sides_in[1].nameprefix, "ara", 3);
    sides_in[1].palette = 21;
    sides_in[1].stone = 22;
    sides_in[1].frozen = 23;
    FeatureSources sources;
    sources.sides = sides_in;
    sources.side_count = 2;
    sources.feature_palette = 41;
    const char text[] = "[Body]{ object=ARAknight; isstone=1; }\n"
                        "[Other]{ object=monboar; }\n";
    const FeatureTable table = load_one(text, &sources);
    OA_CHECK(table.features[0].palette == 21);
    OA_CHECK(table.features[0].stone == 22 && table.features[0].frozen == 23);
    OA_CHECK((table.features[0].flags & OA_KINGDOMS_FEATURE_PICTURE) == 0);
    OA_CHECK((table.features[0].flags & OA_KINGDOMS_FEATURE_STONE) != 0);
    OA_CHECK(table.features[1].palette == 41);
    OA_CHECK(table.features[1].stone == 0 && table.features[1].frozen == 0);
}

// An object key with no value still makes a model feature, and its empty
// name is kept.
void an_empty_object_is_still_a_model() {
    const char text[] = "[Bare]{ object=; filename=Stone; seqname=grow; }\n";
    const FeatureTable table = load_one(text);
    const KingdomsFeature& feature = only(table);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_PICTURE) == 0);
    OA_CHECK(feature.filename[0] == '\0');
    OA_CHECK(table.text[0].present == features::key_object);
    OA_CHECK(table.text[0].object[0] == '\0');
}

// Wrecks the table lacks are appended dead first, then burnt, whatever order
// the section writes the keys in.
void wrecks_append_dead_then_burnt() {
    const char text[] = "[Hut]{ featureburnt=HutAsh; featuredead=HutRuin; }\n"
                        "[HutAsh]{ damage=1; }\n"
                        "[HutRuin]{ damage=2; }\n";
    const char* names[] = {"Hut"};
    FeatureTable table;
    const FeatureFile file{text, static_cast<uint32_t>(std::strlen(text))};
    OA_CHECK(
        features::load_names(
            std::span<const FeatureFile>(&file, 1), names, &table, nullptr, nullptr
        )
    );
    OA_CHECK(table.features.size() == 3);
    if (table.features.size() != 3)
        return;
    OA_CHECK(same_text(table.features[1].name, "HutRuin"));
    OA_CHECK(same_text(table.features[2].name, "HutAsh"));
    OA_CHECK(table.features[0].dead_feature == 1);
    OA_CHECK(table.features[0].burnt_feature == 2);
    OA_CHECK(same_text(table.text[0].dead, "HutRuin"));
    OA_CHECK(same_text(table.text[0].burnt, "HutAsh"));
}

struct HostLog {
    int pictures = 0;
    int models = 0;
    int weapons = 0;
    int cursors = 0;
    uint32_t sequence_picture = 0xffffffffu;
    std::vector<uint8_t> modes;
    std::vector<uint32_t> marked;
};

uint32_t host_picture(void* user, const char* filename) {
    auto* log = static_cast<HostLog*>(user);
    if (log->pictures == 0)
        OA_CHECK(same_text(filename, "Tree"));
    ++log->pictures;
    return 70;
}

uint32_t host_sequence(void* user, uint32_t picture, const char* name) {
    auto* log = static_cast<HostLog*>(user);
    log->sequence_picture = picture;
    if (same_text(name, "burn"))
        return 80;
    if (same_text(name, "die"))
        return 81;
    if (same_text(name, "grow"))
        return 82;
    return 83;
}

uint32_t host_flame(void* /*user*/, const char* name) {
    return same_text(name, "front") ? 90 : 91;
}

uint32_t host_model(void* user, const char* object_name) {
    auto* log = static_cast<HostLog*>(user);
    ++log->models;
    OA_CHECK(same_text(object_name, "pillar"));
    return 60;
}

uint32_t host_weapon(void* user, const oa::formats::tdf::Block* block) {
    auto* log = static_cast<HostLog*>(user);
    ++log->weapons;
    OA_CHECK(block != nullptr);
    OA_CHECK(same_text(oa::formats::tdf::find_value(block, "name"), "TreeBurn"));
    return 50;
}

void host_mark(void* user, uint32_t sequence, uint8_t mode) {
    auto* log = static_cast<HostLog*>(user);
    log->marked.push_back(sequence);
    log->modes.push_back(mode);
}

void host_cursor(void* user, oa::kingdoms::KingdomsFeatureCursor* cursor, uint32_t sequence) {
    auto* log = static_cast<HostLog*>(user);
    ++log->cursors;
    cursor->frame = static_cast<uint16_t>(sequence);
    cursor->sequence = sequence;
}

void host_opens_pictures_and_a_burn_weapon_block() {
    HostLog log;
    FeatureHost host;
    host.user = &log;
    host.open_picture = host_picture;
    host.open_sequence = host_sequence;
    host.open_flame = host_flame;
    host.open_model = host_model;
    host.open_burn_weapon = host_weapon;
    host.mark_sequence = host_mark;
    host.start_cursor = host_cursor;
    FeatureSources sources;
    sources.host = &host;
    const char text[] = "[Lit]{\n"
                        "filename=Tree; animating=1; seqname=grow; seqnameshad=shade; "
                        "seqnameburn=burn; seqnamedie=die;\n"
                        "seqnamefrontflame=front; seqnamebackflame=back;\n"
                        "[BurnWeapon]{ name=TreeBurn; }\n"
                        "}\n"
                        "[Keyed]{ filename=Other; burnweapon=TreeBurn; }\n"
                        "[Pillar]{ object=pillar; animating=1; seqname=grow; }\n";
    const FeatureTable table = load_one(text, &sources);
    OA_CHECK(log.pictures == 2);
    OA_CHECK(table.features[0].gaf == 70);
    OA_CHECK(table.features[0].seq_name == 82);
    OA_CHECK(table.features[0].seq_name_burn == 80);
    OA_CHECK(table.features[0].seq_name_die == 81);
    OA_CHECK(table.features[0].seq_name_front_flame == 90);
    OA_CHECK(table.features[0].seq_name_back_flame == 91);
    OA_CHECK(table.features[0].burn_weapon == 50);
    OA_CHECK(log.weapons == 1);
    OA_CHECK((table.text[1].present & features::key_burn_weapon) == 0);
    OA_CHECK(table.features[1].burn_weapon == 0);
    OA_CHECK(log.models == 1);
    OA_CHECK(table.features[2].model == 60);
    OA_CHECK(log.cursors == 2);
    OA_CHECK(table.features[0].animation_cursor.frame == 82);
    OA_CHECK(table.features[0].animation_cursor.sequence == 82);
    OA_CHECK(table.features[2].animation_cursor.frame == 0);
    bool burn_closed = false;
    bool burn_opened = false;
    for (std::size_t index = 0; index < log.marked.size(); ++index) {
        if (log.marked[index] == 80 && log.modes[index] == 0)
            burn_closed = true;
        if (log.marked[index] == 80 && log.modes[index] == 1)
            burn_opened = true;
    }
    OA_CHECK(burn_closed && burn_opened);
    OA_CHECK(log.sequence_picture == 70);

    const char reuse[] = "[Lit]{ filename=Tree; seqname=grow; }\n"
                         "[Again]{ filename=Tree; seqname=later; }\n";
    HostLog again;
    host.user = &again;
    const FeatureTable reused = load_one(reuse, &sources);
    OA_CHECK(again.pictures == 1);
    OA_CHECK(reused.features[1].gaf == 0);
    OA_CHECK(again.sequence_picture == 70);
}

void a_joined_damage_line_is_not_damage() {
    const char text[] = "[ZonRuin12]\n"
                        "\t{\n"
                        "\tindestructible=1;\n"
                        ";\n"
                        "\tdamage = 4000;\n"
                        "\tblocking=1;\n"
                        "\t}\n";
    const FeatureTable table = load_one(text);
    const KingdomsFeature& feature = only(table);
    OA_CHECK(feature.damage == 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_BLOCKING) != 0);
    OA_CHECK((feature.flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
}

void broken_text_clears_the_table() {
    FeatureTable table = load_one("[Rock]{ damage=1; }\n");
    OA_CHECK(table.features.size() == 1);
    oa::formats::tdf::ParseError error;
    OA_CHECK(!features::load_text("[[[", 3, &table, nullptr, &error));
    OA_CHECK(table.features.empty());
    OA_CHECK(error.status != oa::formats::tdf::ParseStatus::ok);
    OA_CHECK(!features::load_text(nullptr, 0, &table, nullptr, nullptr));
    OA_CHECK(!features::load_catalog({}, nullptr, nullptr, nullptr));
    const char* names[] = {"Missing"};
    const FeatureFile file{"[Rock]{ }\n", 10};
    OA_CHECK(!features::load_names(
        std::span<const FeatureFile>(&file, 1), names, &table, nullptr, nullptr
    ));
    OA_CHECK(table.features.empty());
}

void expect_feature(const FeatureTable& table, const char* name, const KingdomsFeature** out) {
    const uint16_t index = features::find(&table, name);
    if (index == kNone) {
        std::fprintf(stderr, "missing feature %s\n", name);
        OA_CHECK(index != kNone);
        *out = nullptr;
        return;
    }
    *out = &table.features[index];
}

void expect_flags(const char* name, uint32_t flags, uint32_t want) {
    if (flags != want)
        std::fprintf(stderr, "%s flags %u want %u\n", name, flags, want);
    OA_CHECK(flags == want);
}

bool filename_seen_before(const FeatureTable& table, uint16_t index, const char* filename) {
    for (uint16_t earlier = 0; earlier < index; ++earlier) {
        if (std::strncmp(table.features[earlier].filename, filename, 16) == 0)
            return true;
    }
    return false;
}

// Lists every feature file by asking each directory again. A directory row
// belongs to one archive, and staying in that archive would skip a file that
// only another archive holds in the same folder.
void collect_feature_files(
    const oa::AssetStore& store, const std::string& directory, std::vector<std::string>* paths
) {
    for (const oa::FoundEntry& entry : store.find(directory + "\\*")) {
        if (entry.name == "." || entry.name == "..")
            continue;
        const std::string child = directory + "\\" + entry.name;
        if (entry.directory)
            collect_feature_files(store, child, paths);
        else if (oa::match_wildcard(entry.name, "*.tdf"))
            paths->push_back(child);
    }
}

void installed_features() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed features");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    std::vector<std::string> paths;
    collect_feature_files(store, "features", &paths);
    if (paths.size() != 412)
        std::fprintf(stderr, "feature files %zu\n", paths.size());
    OA_CHECK(paths.size() == 412);
    features::FeatureFiles opened;
    features::net_list_feature_files(store, opened);
    OA_CHECK(opened.documents.size() == 412);
    features::release_feature_files(opened);
    OA_CHECK(opened.documents.empty());

    std::vector<std::string> bytes;
    std::vector<FeatureFile> files;
    bytes.reserve(paths.size());
    files.reserve(paths.size());
    for (const std::string& path : paths) {
        const oa::AssetData data = store.read(path);
        bytes.emplace_back(reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size());
    }
    for (const std::string& text : bytes)
        files.push_back(FeatureFile{text.data(), static_cast<uint32_t>(text.size())});

    std::vector<std::string> class_names;
    std::vector<std::string> class_paths = store.scan_recursive("gamedata\\soundclasses", "*.tdf");
    if (class_paths.empty())
        class_paths = store.scan_recursive("GameData\\soundclasses", "*.tdf");
    for (const std::string& path : class_paths) {
        const oa::AssetData data = store.read(path);
        oa::formats::tdf::OwnedDocument document;
        OA_CHECK(document.parse(
            std::string_view(reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()),
            nullptr
        ));
        const uint32_t count = oa::formats::tdf::child_count(document.root());
        for (uint32_t index = 0; index < count; ++index) {
            const oa::formats::tdf::Block* section =
                oa::formats::tdf::child_at(document.root(), index);
            if (section != nullptr && section->name != nullptr)
                class_names.emplace_back(section->name);
        }
    }
    std::vector<const char*> class_ptrs;
    class_ptrs.reserve(class_names.size());
    for (const std::string& name : class_names)
        class_ptrs.push_back(name.c_str());

    const oa::AssetData side_file = store.read("gamedata/sidedata.tdf");
    sides::SideTable side_table;
    OA_CHECK(
        sides::load_text(
            reinterpret_cast<const char*>(side_file.bytes.data()),
            static_cast<uint32_t>(side_file.bytes.size()),
            &side_table,
            nullptr
        )
    );
    OA_CHECK(side_table.count >= 4);
    OA_CHECK(same_text(side_table.sides[0].nameprefix, "ARA"));
    OA_CHECK(same_text(side_table.sides[1].nameprefix, "TAR"));
    const KingdomsSide* mon_side = nullptr;
    const KingdomsSide* npc_side = nullptr;
    for (int32_t index = 0; index < side_table.count; ++index) {
        if (same_text(side_table.sides[index].nameprefix, "MON"))
            mon_side = &side_table.sides[index];
        if (same_text(side_table.sides[index].nameprefix, "NPC"))
            npc_side = &side_table.sides[index];
    }
    OA_CHECK(mon_side != nullptr && npc_side != nullptr);

    FeatureSources sources;
    sources.sides = side_table.sides;
    sources.side_count = side_table.count;
    sources.feature_palette = 41;
    sources.sound_classes = class_ptrs.data();
    sources.sound_class_count = static_cast<int32_t>(class_ptrs.size());

    FeatureTable table;
    oa::formats::tdf::ParseError error;
    if (!features::load_catalog(files, &table, &sources, &error)) {
        std::fprintf(stderr, "catalog: %s\n", oa::formats::tdf::describe(error).c_str());
        OA_CHECK(false);
        return;
    }
    OA_CHECK(table.features.size() == table.text.size());
    OA_CHECK(table.features.size() >= 412);

    std::vector<std::string> unique;
    for (const FeatureFile& file : files) {
        oa::formats::tdf::OwnedDocument document;
        OA_CHECK(document.parse(std::string_view(file.text, file.length), nullptr));
        const uint32_t count = oa::formats::tdf::child_count(document.root());
        for (uint32_t index = 0; index < count; ++index) {
            const char* name = oa::formats::tdf::child_at(document.root(), index)->name;
            bool found = false;
            for (const std::string& have : unique) {
                if (oa::formats::tdf::compare_nocase(have.c_str(), name) == 0)
                    found = true;
            }
            if (!found)
                unique.emplace_back(name);
        }
    }
    if (unique.size() != table.features.size())
        std::fprintf(stderr, "unique %zu loaded %zu\n", unique.size(), table.features.size());
    OA_CHECK(unique.size() == table.features.size());

    int32_t jungle = -1;
    int32_t seatown = -1;
    for (int32_t index = 0; index < sources.sound_class_count; ++index) {
        if (oa::formats::tdf::compare_nocase(
                class_ptrs[static_cast<std::size_t>(index)], "jungle"
            ) == 0 &&
            jungle < 0)
            jungle = index;
        if (oa::formats::tdf::compare_nocase(
                class_ptrs[static_cast<std::size_t>(index)], "seatown"
            ) == 0 &&
            seatown < 0)
            seatown = index;
    }
    OA_CHECK(jungle >= 0 && seatown >= 0);

    const uint32_t picture_auto =
        OA_KINGDOMS_FEATURE_PICTURE | OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE;
    const KingdomsFeature* feature = nullptr;

    expect_feature(table, "AraAmbJungle", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_INDESTRUCTIBLE |
                              OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO;
        expect_flags("AraAmbJungle", feature->flags, want);
        OA_CHECK(same_text(feature->description, "Jungle Sound"));
        OA_CHECK(feature->damage == 3000);
        OA_CHECK(feature->footprint_x == 1 && feature->footprint_z == 1);
        OA_CHECK(feature->sound_class == jungle);
        OA_CHECK(feature->sound_delay == 60 && feature->sound_variance == 30);
        OA_CHECK(feature->gaf == 0 && feature->burn_weapon == 0);
        const uint16_t index = features::find(&table, "AraAmbJungle");
        OA_CHECK((table.text[index].present & features::key_shadow) != 0);
        OA_CHECK(table.text[index].shadow[0] == '\0');
        OA_CHECK(same_text(table.text[index].filename, "AraNoise"));
    }

    expect_feature(table, "AraAmbSeaTown", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_INDESTRUCTIBLE |
                              OA_KINGDOMS_FEATURE_NO_DISPLAY_INFO;
        expect_flags("AraAmbSeaTown", feature->flags, want);
        OA_CHECK(same_text(feature->description, "Seatown Sound"));
        OA_CHECK(feature->sound_class == seatown);
        OA_CHECK(feature->sound_delay == 60 && feature->sound_variance == 30);
        const uint16_t index = features::find(&table, "AraAmbSeaTown");
        OA_CHECK(same_text(table.text[index].filename, "AraNoise"));
        const bool earlier = filename_seen_before(table, index, "AraNoise");
        if (earlier)
            OA_CHECK(std::memcmp(feature->filename, "REUSE", 6) == 0);
        else
            OA_CHECK(std::memcmp(feature->filename, "AraNoise", 8) == 0);
    }

    expect_feature(table, "monboar_stone", &feature);
    if (feature != nullptr && mon_side != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE | OA_KINGDOMS_FEATURE_DECAYS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_RECLAIMABLE |
                              OA_KINGDOMS_FEATURE_RESURRECTABLE | OA_KINGDOMS_FEATURE_STONE;
        expect_flags("monboar_stone", feature->flags, want);
        OA_CHECK(same_text(feature->description, "Stone Boar"));
        OA_CHECK(feature->damage == 4000);
        OA_CHECK(feature->footprint_x == 2 && feature->footprint_z == 2);
        OA_CHECK(feature->palette == mon_side->palette);
        OA_CHECK(feature->stone == mon_side->stone && feature->frozen == mon_side->frozen);
        OA_CHECK(feature->model == 0);
    }

    expect_feature(table, "araarch_frozen", &feature);
    if (feature != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE | OA_KINGDOMS_FEATURE_DECAYS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_RECLAIMABLE |
                              OA_KINGDOMS_FEATURE_RESURRECTABLE | OA_KINGDOMS_FEATURE_FROZEN;
        expect_flags("araarch_frozen", feature->flags, want);
        OA_CHECK(feature->damage == 10);
        OA_CHECK(same_text(feature->description, "Frozen Archer"));
        OA_CHECK(feature->palette == side_table.sides[0].palette);
        OA_CHECK(feature->stone == side_table.sides[0].stone);
        OA_CHECK(feature->frozen == side_table.sides[0].frozen);
    }

    expect_feature(table, "araarch_dead", &feature);
    if (feature != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE | OA_KINGDOMS_FEATURE_DECAYS |
                              OA_KINGDOMS_FEATURE_RECLAIMABLE | OA_KINGDOMS_FEATURE_RESURRECTABLE |
                              OA_KINGDOMS_FEATURE_ANIMATABLE | OA_KINGDOMS_FEATURE_NO_SHADOW;
        expect_flags("araarch_dead", feature->flags, want);
        OA_CHECK(feature->damage == 440);
        OA_CHECK(feature->decompose_time == 900);
        OA_CHECK(same_text(feature->description, "Archer Corpse"));
        OA_CHECK(feature->palette == side_table.sides[0].palette);
    }

    expect_feature(table, "ARAWALL", &feature);
    if (feature != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_DECAYS | OA_KINGDOMS_FEATURE_BLOCKING |
                              OA_KINGDOMS_FEATURE_BUILDING | OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY;
        expect_flags("ARAWALL", feature->flags, want);
        OA_CHECK(feature->damage == 30000);
        OA_CHECK(feature->height == 55);
        OA_CHECK(feature->footprint_x == 2 && feature->footprint_z == 2);
        OA_CHECK(same_text(feature->description, "Wall"));
        OA_CHECK(feature->palette == side_table.sides[0].palette);
        OA_CHECK(feature->dead_feature == features::find(&table, "npcwreck2x2"));
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE) == 0);
    }

    expect_feature(table, "npcwreck2x2", &feature);
    if (feature != nullptr && npc_side != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_AUTO_RECLAIMABLE | OA_KINGDOMS_FEATURE_DECAYS |
                              OA_KINGDOMS_FEATURE_RECLAIMABLE;
        expect_flags("npcwreck2x2", feature->flags, want);
        OA_CHECK(feature->damage == 2000);
        OA_CHECK(same_text(feature->description, "Debris"));
        OA_CHECK(feature->palette == npc_side->palette);
        OA_CHECK(feature->stone == npc_side->stone && feature->frozen == npc_side->frozen);
        OA_CHECK(feature->footprint_x == 2 && feature->footprint_z == 2);
    }

    expect_feature(table, "TARWALL", &feature);
    if (feature != nullptr) {
        const uint32_t want = OA_KINGDOMS_FEATURE_DECAYS | OA_KINGDOMS_FEATURE_BLOCKING |
                              OA_KINGDOMS_FEATURE_BUILDING | OA_KINGDOMS_FEATURE_NO_DRAW_UNDER_GRAY;
        expect_flags("TARWALL", feature->flags, want);
        OA_CHECK(feature->damage == 30000);
        OA_CHECK(feature->height == 55);
        OA_CHECK(feature->palette == side_table.sides[1].palette);
        OA_CHECK(feature->stone == side_table.sides[1].stone);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_PICTURE) == 0);
    }

    expect_feature(table, "ZonRuin01", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_RECLAIMABLE;
        expect_flags("ZonRuin01", feature->flags, want);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK(feature->damage == 3000);
        OA_CHECK(feature->height == 168);
        OA_CHECK(feature->footprint_x == 11 && feature->footprint_z == 13);
        OA_CHECK(feature->dead_feature == features::find(&table, "ZonRuin01a"));
    }

    expect_feature(table, "ZonRuin01a", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_RECLAIMABLE |
                              OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        expect_flags("ZonRuin01a", feature->flags, want);
        OA_CHECK(feature->damage == 2000);
        OA_CHECK(feature->height == 110);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK(same_text(feature->description, "Destroyed Tomb"));
    }

    expect_feature(table, "ZonRuin12", &feature);
    if (feature != nullptr) {
        OA_CHECK(feature->damage == 0);
        OA_CHECK(feature->height == 170);
        OA_CHECK(feature->footprint_x == 14 && feature->footprint_z == 16);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    }

    expect_feature(table, "ZonRuin13", &feature);
    if (feature != nullptr) {
        OA_CHECK(feature->damage == 4000);
        OA_CHECK(feature->height == 170);
        OA_CHECK(feature->footprint_x == 11 && feature->footprint_z == 14);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    }

    expect_feature(table, "Arabuild01", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_FLAMABLE | OA_KINGDOMS_FEATURE_BLOCKING |
                              OA_KINGDOMS_FEATURE_RECLAIMABLE;
        expect_flags("Arabuild01", feature->flags, want);
        OA_CHECK(feature->spark_time == 150);
        OA_CHECK(feature->spread_chance == 40);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK(feature->damage == 10000);
        OA_CHECK(feature->height == 152);
        OA_CHECK(feature->footprint_x == 8 && feature->footprint_z == 6);
        OA_CHECK(feature->burn_weapon == 0);
        const uint16_t index = features::find(&table, "Arabuild01");
        OA_CHECK(same_text(table.text[index].front_flame, "composite02flame"));
        OA_CHECK(same_text(table.text[index].back_flame, "megaflame"));
        OA_CHECK(feature->burnt_feature == features::find(&table, "Arabuild01b"));
    }

    expect_feature(table, "Arabuild01b", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_RECLAIMABLE |
                              OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        expect_flags("Arabuild01b", feature->flags, want);
        OA_CHECK(feature->damage == 3500);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_FLAMABLE) == 0);
    }

    expect_feature(table, "AraMana01", &feature);
    if (feature != nullptr) {
        const uint32_t want =
            picture_auto | OA_KINGDOMS_FEATURE_ANIMATING | OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        expect_flags("AraMana01", feature->flags, want);
        OA_CHECK(feature->sacred_site == 1.0f);
        OA_CHECK(feature->animation_cursor.sequence == 0);
        OA_CHECK(same_text(feature->description, "Sacred Stone"));
    }
    expect_feature(table, "AraMana02", &feature);
    if (feature != nullptr)
        OA_CHECK(feature->sacred_site == 1.5f);
    expect_feature(table, "AraMana03", &feature);
    if (feature != nullptr)
        OA_CHECK(feature->sacred_site == 2.0f);

    expect_feature(table, "AraHenge01", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_BLOCKING | OA_KINGDOMS_FEATURE_INDESTRUCTIBLE;
        expect_flags("AraHenge01", feature->flags, want);
        OA_CHECK(feature->height == 74);
        OA_CHECK(feature->footprint_x == 4 && feature->footprint_z == 3);
        OA_CHECK(feature->sacred_site == 0.0f);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_RECLAIMABLE) == 0);
    }

    expect_feature(table, "CreTree01", &feature);
    if (feature != nullptr) {
        const uint32_t want = picture_auto | OA_KINGDOMS_FEATURE_SHAD_TRANS |
                              OA_KINGDOMS_FEATURE_FLAMABLE | OA_KINGDOMS_FEATURE_BLOCKING |
                              OA_KINGDOMS_FEATURE_RECLAIMABLE | OA_KINGDOMS_FEATURE_DECAYS;
        expect_flags("CreTree01", feature->flags, want);
        OA_CHECK(feature->damage == 1000);
        OA_CHECK(feature->height == 226);
        OA_CHECK(feature->spark_time == 150);
        OA_CHECK(feature->spread_chance == 40);
        OA_CHECK(feature->energy == 250.0f);
        OA_CHECK(feature->burn_weapon == 0);
        OA_CHECK(feature->footprint_x == 1 && feature->footprint_z == 1);
        const uint16_t index = features::find(&table, "CreTree01");
        OA_CHECK((table.text[index].present & features::key_front_flame) != 0);
        OA_CHECK(same_text(table.text[index].dead, "CreTree01a"));
    }

    expect_feature(table, "CreTreesmudge01", &feature);
    if (feature != nullptr) {
        const uint32_t want =
            picture_auto | OA_KINGDOMS_FEATURE_INDESTRUCTIBLE | OA_KINGDOMS_FEATURE_RECLAIMABLE;
        expect_flags("CreTreesmudge01", feature->flags, want);
        OA_CHECK(feature->damage == 100);
        OA_CHECK(same_text(feature->description, "Debris"));
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0);
        OA_CHECK((feature->flags & OA_KINGDOMS_FEATURE_DECAYS) == 0);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_features();
    else {
        empty_section_starts_clear();
        flags_keep_the_low_bit_and_the_low_bytes();
        damage_category_hash_and_sound_delay();
        wrecks_link_and_rot_stops_at_a_permanent_blocker();
        picture_reuse_and_a_long_name();
        object_side_is_the_last_prefix_match();
        an_empty_object_is_still_a_model();
        wrecks_append_dead_then_burnt();
        host_opens_pictures_and_a_burn_weapon_block();
        a_joined_damage_line_is_not_damage();
        broken_text_clears_the_table();
    }
    return oa::test::check_exit_status();
}
