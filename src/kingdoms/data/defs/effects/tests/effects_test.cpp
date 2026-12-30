// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Effect, explosion and damage-flame definitions, including the installed files.
#include "oa/kingdoms/data/defs_effects.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstring>
#include <string>

namespace {

namespace effects = oa::kingdoms::data::defs_effects;

bool same(const char* left, const char* right) {
    if (left == nullptr || right == nullptr)
        return false;
    return std::strcmp(left, right) == 0;
}

bool ends_with(const std::filesystem::path& path, const char* name) {
    const std::string file = path.filename().string();
    const std::string wanted(name);
    if (file.size() != wanted.size())
        return false;
    for (std::size_t index = 0; index < file.size(); ++index) {
        const char left = file[index] >= 'A' && file[index] <= 'Z'
                              ? static_cast<char>(file[index] - 'A' + 'a')
                              : file[index];
        const char right = wanted[index] >= 'A' && wanted[index] <= 'Z'
                               ? static_cast<char>(wanted[index] - 'A' + 'a')
                               : wanted[index];
        if (left != right)
            return false;
    }
    return true;
}

void defaults_and_three_emitters() {
    const char text[] =
        "[bolt]{"
        "width=256;height=32;anchorY=4;maxparticles=1024;startintensity=7;fadespeed=-1;"
        "rise=0;translucent=1;"
        "[palette]{[ramp]{startindex=0;startcolor=254 254 254;endindex=7;endcolor=255 255 255;}}"
        "[emitters]{"
        "[line lightning]{x=1;y=16;updaterate=1;x1=252;y1=16;}"
        "[burst]{x=2;y=3;updateRate=4;}"
        "[spray]{x=1;y=2;dxmin=1.5;dxmax=-0.5;dymin=0;dymax=2;}"
        "}}";
    effects::EffectTable table;
    OA_CHECK(effects::append_effects(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 1);
    OA_CHECK(same(table.effects[0].name, "bolt"));
    const auto& fields = table.effects[0].fields;
    OA_CHECK(fields.name == 0 && fields.surface == 0 && fields.pitch == 0);
    OA_CHECK(fields.palette_handle == 0 && fields.emitters_begin == 0);
    OA_CHECK(fields.width == 256 && fields.height == 32);
    OA_CHECK(fields.anchor_x == 0 && fields.anchor_y == 4);
    OA_CHECK(fields.max_particles == 1024);
    OA_CHECK(fields.start_intensity == (7 << 8));
    OA_CHECK(fields.fade_speed == -256);
    OA_CHECK(fields.rise == 0 && fields.translucent == 1);
    OA_CHECK(fields.palette[0] == 0x00fefefeu);
    OA_CHECK(fields.palette[6] == 0x00fefefeu);
    OA_CHECK(fields.palette[7] == 0x00ffffffu);
    OA_CHECK(fields.packed[0] == 0x0fff);
    OA_CHECK(fields.packed[7] == 0xffff);
    OA_CHECK(table.effects[0].emitter_count == 3);
    const effects::EffectEmitter& lightning = table.effects[0].emitters[0];
    OA_CHECK(lightning.kind == effects::EmitterKind::lightning);
    OA_CHECK(same(lightning.name, "line lightning"));
    OA_CHECK(lightning.x == (1 << 8) && lightning.y == (16 << 8));
    OA_CHECK(lightning.update_rate == 1 && lightning.x1 == (252 << 8));
    OA_CHECK(lightning.y1 == (16 << 8) && lightning.fade == 0);
    const effects::EffectEmitter& burst = table.effects[0].emitters[1];
    OA_CHECK(burst.kind == effects::EmitterKind::burst);
    OA_CHECK(burst.x == (2 << 8) && burst.y == (3 << 8) && burst.update_rate == 4);
    const effects::EffectEmitter& spray = table.effects[0].emitters[2];
    OA_CHECK(spray.kind == effects::EmitterKind::spray);
    OA_CHECK(spray.dx_min == 384 && spray.dx_max == -128);
    OA_CHECK(spray.dy_min == 0 && spray.dy_max == 512);
    OA_CHECK(effects::find_effect(&table, "BOLT") == 0);
    OA_CHECK(effects::find_effect(&table, "missing") == -1);
    effects::reset(&table);
    OA_CHECK(table.count == 0 && table.effects == nullptr);
}

void missing_keys_use_defaults() {
    const char text[] = "[bare]{[palette]{}[emitters]{}}";
    effects::EffectTable table;
    OA_CHECK(effects::append_effects(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 1);
    OA_CHECK(table.effects[0].fields.max_particles == 0x400);
    OA_CHECK(table.effects[0].fields.start_intensity == 0x1000);
    OA_CHECK(table.effects[0].fields.fade_speed == 256);
    OA_CHECK(table.effects[0].fields.width == 0 && table.effects[0].emitter_count == 0);
    OA_CHECK(table.effects[0].fields.packed[0] == 0);
    effects::reset(&table);
}

void failed_sections_are_skipped() {
    const char text[] =
        "[nopalette]{width=1;[emitters]{[burst]{x=1;}}}"
        "[badramp]{[palette]{[ramp]{startindex=4;endindex=1;}}[emitters]{[burst]{}}}"
        "[unknown]{[palette]{[nope]{}}[emitters]{[burst]{}}}"
        "[badkind]{[palette]{}[emitters]{[fountain]{}}}"
        "[kept]{width=9;startintensity=0;"
        "[palette]{[color]{index=2;color=1 2 3;}}[emitters]{[burst]{}}}";
    effects::EffectTable table;
    OA_CHECK(effects::append_effects(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 1);
    OA_CHECK(same(table.effects[0].name, "kept"));
    OA_CHECK(table.effects[0].fields.width == 9);
    OA_CHECK(table.effects[0].fields.palette[2] == 0x00030201u);
    OA_CHECK(table.effects[0].fields.packed[0] == 0);
    effects::reset(&table);
}

void colour_ramp_steps() {
    const char text[] = "[fire]{startintensity=31;fadespeed=-1;"
                        "[palette]{"
                        "[ramp]{startindex=0;startcolor=0 0 0;endindex=15;endcolor=255 0 0;}"
                        "[ramp]{startindex=15;startcolor=255 0 0;endindex=31;endcolor=255 255 0;}"
                        "}[emitters]{}}";
    effects::EffectTable table;
    OA_CHECK(effects::append_effects(text, sizeof text - 1, &table, nullptr));
    const auto& fields = table.effects[0].fields;
    OA_CHECK(fields.palette[0] == 0);
    OA_CHECK(fields.palette[1] == 17);
    OA_CHECK(fields.palette[15] == 0xffu);
    OA_CHECK(fields.palette[16] == 0x0fffu);
    OA_CHECK(fields.palette[31] == 0x0000ffffu);
    OA_CHECK(fields.packed[0] == 0);
    OA_CHECK(fields.packed[31] == 0xfff0);
    effects::reset(&table);
}

void out_of_range_numbers_keep_the_low_bits() {
    const char text[] = "[wide]{fadespeed=1e30;"
                        "[palette]{}[emitters]{[spray]{dxmin=1e30;dxmax=-1e30;}}}"
                        "[shift]{fadespeed=16777216;[palette]{}[emitters]{}}"
                        "[half]{fadespeed=8388608.5;[palette]{}[emitters]{}}";
    effects::EffectTable table;
    OA_CHECK(effects::append_effects(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 3);
    OA_CHECK(table.effects[0].fields.fade_speed == 0);
    const effects::EffectEmitter& spray = table.effects[0].emitters[0];
    OA_CHECK(spray.dx_min == 0 && spray.dx_max == 0);
    OA_CHECK(table.effects[1].fields.fade_speed == 0);
    OA_CHECK(table.effects[2].fields.fade_speed == -2147483520);
    effects::reset(&table);
}

void explosions_keep_every_child() {
    const char text[] = "[small explosion]{[0]{gaf=small1;anim=small1;}[1]{gaf=;anim=;}}"
                        "[Flamey]{[0]{gaf=fx;anim=flame;}}";
    effects::ExplosionTable table;
    OA_CHECK(effects::append_explosions(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 2);
    OA_CHECK(table.classes[0].fields.child_count == 2);
    OA_CHECK(table.classes[0].fields.name == 0 && table.classes[0].fields.sequences == 0);
    OA_CHECK(same(table.classes[0].name, "small explosion"));
    OA_CHECK(same(table.classes[0].pictures[0].gaf, "small1"));
    OA_CHECK(table.classes[0].pictures[1].gaf[0] == '\0');
    OA_CHECK(same(table.classes[1].pictures[0].anim, "flame"));
    OA_CHECK(effects::find_explosion(&table, "FLAMEY") == 1);
    effects::reset(&table);
}

void flames_match_three_names() {
    const char text[] = "[SmallFlame]{gaf=nope;anim=nope;}"
                        "[smallflame]{gaf=flames;anim=flame small;}"
                        "[mediumflame]{gaf=flames;anim=;}"
                        "[other]{gaf=flames;anim=flame;}"
                        "[largeflame]{gaf=flames;anim=flame large;}"
                        "[smallflame]{gaf=flames;anim=flame small 2;}";
    effects::FlameTable table;
    OA_CHECK(effects::append_flames(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.small.count == 2 && table.small.entries == 0);
    OA_CHECK(same(table.small_pictures[0].anim, "flame small"));
    OA_CHECK(same(table.small_pictures[1].anim, "flame small 2"));
    OA_CHECK(table.medium.count == 0 && table.large.count == 1);
    OA_CHECK(same(table.large_pictures[0].gaf, "flames"));
    effects::reset(&table);
}

void broken_text_appends_nothing() {
    effects::EffectTable effects_table;
    effects::ExplosionTable explosions;
    effects::FlameTable flames;
    const char text[] = "[bolt]{width=1";
    OA_CHECK(!effects::append_effects(text, sizeof text - 1, &effects_table, nullptr));
    OA_CHECK(!effects::append_explosions(text, sizeof text - 1, &explosions, nullptr));
    OA_CHECK(!effects::append_flames(text, sizeof text - 1, &flames, nullptr));
    OA_CHECK(!effects::append_effects("", 0, &effects_table, nullptr));
    OA_CHECK(effects_table.count == 0 && explosions.count == 0 && flames.small.count == 0);
}

oa::AssetData read_named(const oa::AssetStore& store, const char* directory, const char* name) {
    return store.read(std::string(directory) + name);
}

template <typename Append>
int load_directory(
    const oa::AssetStore& store, const char* pattern, const char* directory, Append append
) {
    const auto found = store.find(pattern);
    int loaded = 0;
    for (const auto& entry : found) {
        if (entry.directory)
            continue;
        const oa::AssetData file = read_named(store, directory, entry.name.c_str());
        OA_CHECK(!file.bytes.empty());
        OA_CHECK(append(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size())
        ));
        loaded += 1;
    }
    return loaded;
}

void installed_files() {
    const auto folder = oa::test::require_kingdoms_game_directory("effects, explosions and flames");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    effects::EffectTable effects_table;
    const int effect_files = load_directory(
        store,
        "gamedata\\effects\\*.tdf",
        "gamedata/effects/",
        [&](const char* text, uint32_t length) {
            return effects::append_effects(text, length, &effects_table, nullptr);
        }
    );
    OA_CHECK(effect_files == 1);
    OA_CHECK(effects_table.count == 8);
    const oa::AssetData effect_file = store.read("gamedata/effects/effects.tdf");
    OA_CHECK(ends_with(effect_file.source, "IPData.hpi"));

    const int lightning = effects::find_effect(&effects_table, "lightning");
    const int fire = effects::find_effect(&effects_table, "Fire");
    const int blue = effects::find_effect(&effects_table, "bluelight");
    const int creon = effects::find_effect(&effects_table, "creon lightning");
    const int paralyzer = effects::find_effect(&effects_table, "creon paralyzer");
    OA_CHECK(lightning == 0 && fire == 1 && blue == 2 && creon == 6 && paralyzer == 7);

    const auto& bolt = effects_table.effects[lightning].fields;
    OA_CHECK(bolt.width == 256 && bolt.height == 32 && bolt.max_particles == 1024);
    OA_CHECK(bolt.start_intensity == (7 << 8) && bolt.fade_speed == -256);
    OA_CHECK(bolt.translucent == 1 && bolt.rise == 0);
    OA_CHECK(bolt.packed[0] == 0x0fff && bolt.packed[7] == 0xffff);
    OA_CHECK(effects_table.effects[lightning].emitter_count == 2);
    OA_CHECK(effects_table.effects[lightning].emitters[0].x1 == (252 << 8));

    const auto& flame = effects_table.effects[fire].fields;
    OA_CHECK(flame.width == 128 && flame.height == 32 && flame.start_intensity == (31 << 8));
    OA_CHECK(flame.palette[0] == 0 && flame.palette[15] == 0xffu);
    OA_CHECK(flame.palette[31] == 0x0000ffffu);
    OA_CHECK(effects_table.effects[fire].emitter_count == 3);
    OA_CHECK(effects_table.effects[fire].emitters[0].fade == 1);
    OA_CHECK(effects_table.effects[fire].emitters[0].x1 == (100 << 8));

    OA_CHECK(effects_table.effects[blue].fields.width == 256);
    OA_CHECK(effects_table.effects[blue].fields.start_intensity == (7 << 8));
    OA_CHECK(effects_table.effects[blue].emitter_count == 2);

    const auto& creon_fields = effects_table.effects[creon].fields;
    OA_CHECK(creon_fields.height == 40 && creon_fields.max_particles == 512);
    OA_CHECK(creon_fields.start_intensity == (1 << 8) && creon_fields.fade_speed == -1024);
    OA_CHECK(creon_fields.palette[0] == 0x00fabebeu);
    OA_CHECK(creon_fields.palette[127] == 0x00ffc8c8u);
    OA_CHECK(effects_table.effects[creon].emitter_count == 1);

    const auto& paralyzer_fields = effects_table.effects[paralyzer].fields;
    OA_CHECK(paralyzer_fields.height == 100 && paralyzer_fields.fade_speed == -2560);
    OA_CHECK(paralyzer_fields.start_intensity == (127 << 8));
    OA_CHECK(effects_table.effects[paralyzer].emitter_count == 3);
    OA_CHECK(effects_table.effects[paralyzer].emitters[2].x1 == (128 << 8));

    const int beam = effects::find_effect(&effects_table, "creon lightbeam");
    OA_CHECK(beam >= 0 && effects_table.effects[beam].emitter_count == 2);
    const effects::EffectEmitter& beam_emitter = effects_table.effects[beam].emitters[0];
    OA_CHECK(beam_emitter.y == (14 << 8));
    OA_CHECK(beam_emitter.x1 == (255 << 8) && beam_emitter.y1 == (12 << 8));
    effects::reset(&effects_table);

    effects::ExplosionTable explosions;
    const int explosion_files = load_directory(
        store,
        "gamedata\\explosions\\*.tdf",
        "gamedata/explosions/",
        [&](const char* text, uint32_t length) {
            return effects::append_explosions(text, length, &explosions, nullptr);
        }
    );
    OA_CHECK(explosion_files == 1);
    const oa::AssetData explosion_file = store.read("gamedata/explosions/explosions.tdf");
    OA_CHECK(ends_with(explosion_file.source, "V3Rocket.hpi"));
    OA_CHECK(explosions.count == 31);
    OA_CHECK(same(explosions.classes[0].name, "small explosion"));
    OA_CHECK(explosions.classes[0].fields.child_count == 4);
    OA_CHECK(same(explosions.classes[0].pictures[0].gaf, "small1"));
    OA_CHECK(same(explosions.classes[0].pictures[3].anim, "small4"));
    OA_CHECK(same(explosions.classes[1].name, "medium explosion"));
    OA_CHECK(explosions.classes[1].fields.child_count == 4);
    OA_CHECK(same(explosions.classes[2].name, "large explosion"));
    OA_CHECK(same(explosions.classes[8].name, "xlarge smoke explosion"));
    OA_CHECK(effects::find_explosion(&explosions, "flamey") == 16);
    OA_CHECK(same(explosions.classes[30].name, "Soul Stealer"));
    OA_CHECK(same(explosions.classes[30].pictures[0].gaf, "flamevortexstart"));
    effects::reset(&explosions);

    effects::FlameTable flames;
    const int flame_files = load_directory(
        store,
        "gamedata\\damageflames\\*.tdf",
        "gamedata/damageflames/",
        [&](const char* text, uint32_t length) {
            return effects::append_flames(text, length, &flames, nullptr);
        }
    );
    OA_CHECK(flame_files == 1);
    const oa::AssetData flame_file = store.read("gamedata/damageflames/damageflames.tdf");
    OA_CHECK(ends_with(flame_file.source, "data.hpi"));
    OA_CHECK(flames.small.count == 1 && flames.medium.count == 1 && flames.large.count == 1);
    OA_CHECK(same(flames.small_pictures[0].gaf, "flames"));
    OA_CHECK(same(flames.small_pictures[0].anim, "flame small"));
    OA_CHECK(same(flames.medium_pictures[0].anim, "flame medium"));
    OA_CHECK(same(flames.large_pictures[0].anim, "flame large"));
    effects::reset(&flames);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_files();
    else {
        defaults_and_three_emitters();
        missing_keys_use_defaults();
        failed_sections_are_skipped();
        colour_ramp_steps();
        out_of_range_numbers_keep_the_low_bits();
        explosions_keep_every_child();
        flames_match_three_names();
        broken_text_appends_nothing();
    }
    return oa::test::check_exit_status();
}
