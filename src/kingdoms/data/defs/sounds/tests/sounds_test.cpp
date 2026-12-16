// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound classes: weighted pools, the name registry, and the installed files.
#include "oa/kingdoms/data/defs_sounds.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

namespace sounds = oa::kingdoms::data::defs_sounds;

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

const sounds::SoundPool* pool_named(const sounds::SoundClass& sound_class, const char* name) {
    for (int32_t index = 0; index < sound_class.pool_count; ++index) {
        if (same(sound_class.pools[index].name, name))
            return &sound_class.pools[index];
    }
    return nullptr;
}

void unprioritized_values_are_the_names() {
    const char text[] =
        "[jungle]{[Default]{sound0=jungle1.wav;sound1=jungle2.wav;sound2=jungle2.wav;}}"
        "[town]{prioritized=2;[default]{sound0=town1.wav;}}";
    sounds::SoundClassTable table;
    sounds::SoundNameTable names;
    OA_CHECK(sounds::append_classes(text, sizeof text - 1, &table, &names, false, nullptr));
    OA_CHECK(table.count == 2);
    OA_CHECK(same(table.classes[0].name, "jungle"));
    OA_CHECK(table.classes[0].pool_count == 1);
    OA_CHECK(same(table.classes[0].pools[0].name, "Default"));
    OA_CHECK(table.classes[0].pools[0].count == 3);
    OA_CHECK(table.classes[0].pools[0].weight_total == 3);
    OA_CHECK(table.classes[0].pools[0].choices[0].sound_id == 0);
    OA_CHECK(table.classes[0].pools[0].choices[1].sound_id == 1);
    OA_CHECK(table.classes[0].pools[0].choices[2].sound_id == 1);
    OA_CHECK(table.classes[0].pools[0].choices[0].deferred_name == nullptr);
    OA_CHECK(same(names.names[0], "jungle1.wav"));
    OA_CHECK(same(names.names[1], "jungle2.wav"));
    OA_CHECK(names.count == 3);
    OA_CHECK(same(table.classes[1].pools[0].name, "default"));
    OA_CHECK(table.classes[1].pools[0].choices[0].weight == 1.0f);
    OA_CHECK(sounds::find_class(&table, "JUNGLE") == 0);
    OA_CHECK(sounds::find_class(&table, "missing") == -1);
    sounds::reset(&table);
    sounds::reset(&names);
}

void prioritized_keys_follow_sorted_order() {
    const char text[] = "[unit]{prioritized=1;"
                        "[select]{_04-c=100; 133uaz01=1;133uaz03=1;}"
                        "[move]{tail=0.6;head=0.6;mid=0.6;}"
                        "[attack]{one=1.5;two=1.5;}"
                        "}";
    sounds::SoundClassTable table;
    sounds::SoundNameTable names;
    OA_CHECK(sounds::append_classes(text, sizeof text - 1, &table, &names, false, nullptr));
    const sounds::SoundPool* select = pool_named(table.classes[0], "select");
    OA_CHECK(select != nullptr && select->count == 3 && select->weight_total == 102);
    OA_CHECK(select->choices[0].sound_id == 0 && same(names.names[0], "133uaz01"));
    OA_CHECK(select->choices[1].sound_id == 1 && same(names.names[1], "133uaz03"));
    OA_CHECK(select->choices[2].sound_id == 2 && same(names.names[2], "_04-c"));
    OA_CHECK(select->choices[0].weight == 1.0f && select->choices[2].weight == 100.0f);
    const sounds::SoundPool* move = pool_named(table.classes[0], "move");
    float move_total = 0.0f;
    move_total = move_total + 0.6f;
    move_total = move_total + 0.6f;
    move_total = move_total + 0.6f;
    OA_CHECK(move != nullptr && move->weight_total == move_total);
    const sounds::SoundPool* attack = pool_named(table.classes[0], "attack");
    OA_CHECK(attack != nullptr && attack->weight_total == 3.0f);
    sounds::reset(&table);
}

void deferred_names_skip_the_registry() {
    const char text[] = "[horn]{prioritized=0;[default]{sound0=horn.wav;}}";
    sounds::SoundClassTable table;
    sounds::SoundNameTable names;
    names.count = 4;
    OA_CHECK(sounds::append_classes(text, sizeof text - 1, &table, &names, true, nullptr));
    OA_CHECK(names.count == 4);
    OA_CHECK(table.classes[0].pools[0].choices[0].sound_id == 0);
    OA_CHECK(same(table.classes[0].pools[0].choices[0].deferred_name, "horn.wav"));
    sounds::reset(&table);
    sounds::reset(&names);
}

void registry_reuses_and_stops_at_1023() {
    sounds::SoundNameTable names;
    OA_CHECK(sounds::sound_names_take(&names, "Boom.wav") == 0);
    OA_CHECK(sounds::sound_names_take(&names, "boom.wav") == 0);
    OA_CHECK(names.count == 1);
    char long_name[40];
    std::memset(long_name, 'A', sizeof long_name);
    long_name[39] = '\0';
    OA_CHECK(sounds::sound_names_take(&names, long_name) == 1);
    long_name[32] = 'Z';
    OA_CHECK(sounds::sound_names_take(&names, long_name) == 1);
    long_name[31] = 'B';
    OA_CHECK(sounds::sound_names_take(&names, long_name) == 2);
    OA_CHECK(names.names[1][31] == 'A');
    OA_CHECK(names.names[2][31] == 'B');
    for (int index = names.count; index < 1023; ++index) {
        char label[16];
        std::snprintf(label, sizeof label, "n%d", index);
        OA_CHECK(sounds::sound_names_take(&names, label) == static_cast<uint32_t>(index));
    }
    OA_CHECK(names.count == 1023);
    OA_CHECK(sounds::sound_names_take(&names, "one-more") == 0);
    OA_CHECK(names.count == 1023);
    OA_CHECK(sounds::sound_names_take(&names, "Boom.wav") == 0);
    sounds::reset(&names);
    OA_CHECK(names.count == 0);
}

void broken_text_appends_nothing() {
    sounds::SoundClassTable table;
    sounds::SoundNameTable names;
    const char text[] = "[unit]{prioritized=1";
    OA_CHECK(!sounds::append_classes(text, sizeof text - 1, &table, &names, false, nullptr));
    OA_CHECK(!sounds::append_classes(nullptr, 4, &table, &names, false, nullptr));
    OA_CHECK(table.count == 0 && names.count == 0);
}

void load_one(
    const oa::AssetStore& store,
    const char* path,
    sounds::SoundClassTable* table,
    sounds::SoundNameTable* names
) {
    const oa::AssetData file = store.read(path);
    OA_CHECK(!file.bytes.empty());
    OA_CHECK(
        sounds::append_classes(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size()),
            table,
            names,
            false,
            nullptr
        )
    );
}

void installed_files() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed sound classes");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto found = store.find("gamedata\\soundclasses\\*.tdf");
    int files = 0;
    sounds::SoundClassTable all;
    sounds::SoundNameTable scratch;
    for (const auto& entry : found) {
        if (entry.directory)
            continue;
        const oa::AssetData file = store.read(std::string("gamedata/soundclasses/") + entry.name);
        OA_CHECK(!file.bytes.empty());
        OA_CHECK(
            sounds::append_classes(
                reinterpret_cast<const char*>(file.bytes.data()),
                static_cast<uint32_t>(file.bytes.size()),
                &all,
                &scratch,
                false,
                nullptr
            )
        );
        files += 1;
    }
    OA_CHECK(files == 231);
    OA_CHECK(all.count == 253);
    oa::kingdoms::KingdomsGame game{};
    sounds::SoundClassTable loaded;
    sounds::load_sound_classes(store, loaded, {.game = game, .disabled = true});
    OA_CHECK(loaded.count == 253);
    OA_CHECK(game.sound_count == scratch.count);
    OA_CHECK(std::memcmp(game.sound_name, scratch.names, sizeof scratch.names) == 0);
    sounds::reset(&loaded);
    sounds::reset(&all);
    sounds::reset(&scratch);

    sounds::SoundClassTable table;
    sounds::SoundNameTable names;
    const oa::AssetData ambient = store.read("gamedata/soundclasses/ambient.tdf");
    OA_CHECK(ends_with(ambient.source, "data.hpi"));
    load_one(store, "gamedata/soundclasses/ambient.tdf", &table, &names);
    const int jungle = sounds::find_class(&table, "jungle");
    OA_CHECK(jungle == 0);
    const sounds::SoundPool* jungle_pool = pool_named(table.classes[jungle], "Default");
    OA_CHECK(jungle_pool != nullptr && jungle_pool->count == 4 && jungle_pool->weight_total == 4);
    OA_CHECK(jungle_pool->choices[0].sound_id == 0 && same(names.names[0], "jungle1.wav"));
    OA_CHECK(jungle_pool->choices[1].sound_id == 1 && jungle_pool->choices[2].sound_id == 1);
    OA_CHECK(same(names.names[2], "jungle3.wav"));
    sounds::reset(&table);
    sounds::reset(&names);

    const oa::AssetData women = store.read("gamedata/soundclasses/133_zhon_women.tdf");
    OA_CHECK(ends_with(women.source, "data.hpi"));
    load_one(store, "gamedata/soundclasses/133_zhon_women.tdf", &table, &names);
    OA_CHECK(same(table.classes[0].name, "133_Zhon_Women"));
    const sounds::SoundPool* select = pool_named(table.classes[0], "select");
    OA_CHECK(select != nullptr && select->count == 5 && select->weight_total == 104);
    OA_CHECK(same(names.names[select->choices[0].sound_id], "133uaz01"));
    OA_CHECK(same(names.names[select->choices[4].sound_id], "_04-c"));
    OA_CHECK(select->choices[4].weight == 100.0f);
    const sounds::SoundPool* attack = pool_named(table.classes[0], "attack");
    OA_CHECK(attack != nullptr && attack->weight_total == 107);
    sounds::reset(&table);
    sounds::reset(&names);

    load_one(store, "gamedata/soundclasses/168_excited.tdf", &table, &names);
    OA_CHECK(same(table.classes[0].name, "168_Excited"));
    const sounds::SoundPool* excited = pool_named(table.classes[0], "attack");
    OA_CHECK(excited != nullptr && excited->count == 5 && excited->weight_total == 120);
    OA_CHECK(same(names.names[excited->choices[0].sound_id], "168gv01"));
    OA_CHECK(same(names.names[excited->choices[4].sound_id], "_12-G+"));
    OA_CHECK(excited->choices[4].weight == 100.0f);
    sounds::reset(&table);
    sounds::reset(&names);

    const oa::AssetData creacad = store.read("gamedata/soundclasses/creacad.tdf");
    OA_CHECK(ends_with(creacad.source, "IPData.hpi"));
    load_one(store, "gamedata/soundclasses/creacad.tdf", &table, &names);
    OA_CHECK(same(table.classes[0].name, "CREACAD") && table.classes[0].pool_count == 6);
    const sounds::SoundPool* creacad_select = pool_named(table.classes[0], "select");
    OA_CHECK(creacad_select != nullptr && creacad_select->weight_total == 4);
    OA_CHECK(same(names.names[creacad_select->choices[0].sound_id], "CREACADSEL1"));
    OA_CHECK(creacad_select->choices[0].weight == 1.0f);
    OA_CHECK(same(names.names[creacad_select->choices[1].sound_id], "TONECRE"));
    OA_CHECK(creacad_select->choices[1].weight == 3.0f);
    sounds::reset(&table);
    sounds::reset(&names);

    const oa::AssetData catalog = store.read("gamedata/soundclasses/soundclasses.tdf");
    OA_CHECK(ends_with(catalog.source, "V3Rocket.hpi"));
    load_one(store, "gamedata/soundclasses/soundclasses.tdf", &table, &names);
    const int sword = sounds::find_class(&table, "sword");
    OA_CHECK(sword == 0 && table.count == 17);
    const sounds::SoundPool* flesh = pool_named(table.classes[sword], "flesh");
    OA_CHECK(flesh != nullptr && flesh->count == 10 && flesh->weight_total == 10);
    OA_CHECK(same(names.names[flesh->choices[0].sound_id], "SWRDFL01.wav"));
    OA_CHECK(same(names.names[flesh->choices[9].sound_id], "SWRDFL10.wav"));
    const sounds::SoundPool* sword_default = pool_named(table.classes[sword], "default");
    OA_CHECK(sword_default != nullptr && sword_default->count == 1);
    OA_CHECK(same(names.names[sword_default->choices[0].sound_id], "swrdhit1.wav"));
    sounds::reset(&table);
    sounds::reset(&names);

    load_one(store, "gamedata/soundclasses/235_gogetter_builder.tdf", &table, &names);
    OA_CHECK(table.count == 1 && same(table.classes[0].name, "235_GoGetter_Builder"));
    const sounds::SoundPool* gogetter_move = pool_named(table.classes[0], "move");
    float gogetter_total = 0.0f;
    gogetter_total = gogetter_total + 0.1f;
    gogetter_total = gogetter_total + 3.0f;
    gogetter_total = gogetter_total + 3.0f;
    gogetter_total = gogetter_total + 100.0f;
    OA_CHECK(
        gogetter_move != nullptr && gogetter_move->count == 4 &&
        gogetter_move->weight_total == gogetter_total
    );
    sounds::reset(&table);
    sounds::reset(&names);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_files();
    else {
        unprioritized_values_are_the_names();
        prioritized_keys_follow_sorted_order();
        deferred_names_skip_the_registry();
        registry_reuses_and_stops_at_1023();
        broken_text_appends_nothing();
    }
    return oa::test::check_exit_status();
}
