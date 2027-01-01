// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

namespace {

/// Places omitted records before, between and after sixteen ordinary casters.
struct OmittedModelFixture {
    static constexpr uint32_t population = 32;
    BodyLodFixture bodies{};
    oa::UnitDef definition{};
    std::vector<oa::Unit> units{population, bodies.unit};

    OmittedModelFixture() {
        auto& battle = bodies.battle;
        battle.inputs.unit_marker_pixels = 0;
        battle.inputs.geometry_shadow_metadata = battle.inputs.geometry_shadows_in_view = true;
        bodies.instance.pieces()[1].flags &=
            ~static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached);
        battle.draws.models.resize(population, battle.draws.models[0]);
        for (uint32_t at = 0; at < population; ++at) {
            units[at].id = static_cast<uint16_t>(at + 1);
            units[at].type_index = 1;
            auto& draw = battle.draws.models[at];
            draw.model.unit = &units[at];
            draw.model.def = &definition;
            draw.plan.linked.drawn = (at >= 4 && at < 12) || (at >= 16 && at < 24);
        }
    }
};

/// The final omitted record snapshots the completed payload before any run flush.
void check_omitted_model_snapshot(const live::Scene& scene, std::size_t end) {
    const auto& pass = scene.passes.models;
    OA_CHECK(pass.stopped == end && !pass.failure);
    OA_CHECK(pass.draw_vertices == pass.vertices.size());
    OA_CHECK(pass.draw_translucent == scene.translucent_vertices.size());
    OA_CHECK(pass.draw_ranges == pass.unit_ranges.size());
    // The completed model payload is swapped into Scene after the pass joins.
    OA_CHECK(scene.cards.draw_instance == -1);
    auto remarked = scene.cards;
    live::mark_cards(remarked);
    OA_CHECK(joined_card_records(scene.cards) == joined_card_records(remarked));
}

/// Omitted tails retain complete snapshots.
void omitted_model_snapshots() {
    for (const bool enhanced : {false, true}) {
        OmittedModelFixture fixture;
        auto& battle = fixture.bodies.battle;
        battle.inputs.body_lod_enabled = enhanced;
        live::Scene scene;
        for (unsigned frame = 0; frame < 2; ++frame) {
            OA_CHECK(live::build(battle.inputs, scene, battle.error));
            OA_CHECK(battle.error.empty() && !scene.out_of_room);
            OA_CHECK(scene.cards.units.size() == 16 && scene.cards.casts.size() == 16);
            OA_CHECK(scene.body_lod_counts.full_mesh_models == 16);
            check_omitted_model_snapshot(scene, OmittedModelFixture::population);
        }
        // Reusing a previously populated pass must still replace its final mark.
        for (auto& draw : battle.draws.models)
            draw.plan.linked.drawn = false;
        OA_CHECK(live::build(battle.inputs, scene, battle.error));
        OA_CHECK(battle.error.empty() && !scene.out_of_room);
        OA_CHECK(scene.cards.units.empty() && scene.cards.instances.empty());
        OA_CHECK(scene.cards.casts.empty() && scene.cards.cast_corners == 0);
        OA_CHECK(scene.body_lod_counts.full_mesh_models == 0);
        OA_CHECK(scene.body_lod_counts.body_lod_models == 0);
        check_omitted_model_snapshot(scene, OmittedModelFixture::population);
    }
}

/// Omitted stretches retain completed bands while ordered gaps pack new materials.
void omitted_model_material_retries() {
    for (const bool at_end : {false, true}) {
        {
            MultipleModelRangeFixture fixture;
            auto& battle = fixture.bodies.battle;
            OA_CHECK(battle.inputs.body_lod_enabled);
            const auto material =
                at_end ? MultipleModelRangeFixture::suffix : MultipleModelRangeFixture::first_gap;
            battle.draws.models[material].model.prepared = &fixture.unique_material;
            battle.draws.models[material].plan.linked.drawn = false;
            for (const auto gap :
                 {MultipleModelRangeFixture::first_gap, MultipleModelRangeFixture::suffix})
                for (uint32_t before = 1; before <= 3; ++before)
                    battle.draws.models[gap - before].plan.linked.drawn = false;
            // The final suffix is itself omitted when testing a middle pause.
            if (!at_end)
                battle.draws.models[MultipleModelRangeFixture::suffix].plan.linked.drawn = false;
            constexpr auto omitted = uint32_t{6};
            constexpr auto slots = MultipleModelRangeFixture::candidate_slots;
            oa::platform::job_pool::Pool pool(4);
            live::Scene serial, parallel;
            const auto build = [&] {
                battle.inputs.pool = nullptr;
                OA_CHECK(live::build(battle.inputs, serial, battle.error));
                battle.inputs.pool = &pool;
                OA_CHECK(live::build(battle.inputs, parallel, battle.error));
                OA_CHECK(battle.error.empty());
                check_multiple_range_frame(serial, parallel);
                OA_CHECK(serial.passes.models.stopped == MultipleModelRangeFixture::population);
                // Without the packets, the models' bands list them: the last ends them.
                const auto& bands = parallel.passes.model_bands;
                OA_CHECK(
                    (bands.empty() ? parallel.passes.models : bands.back()).stopped ==
                    MultipleModelRangeFixture::population
                );
                OA_CHECK(serial.body_lod_counts.body_lod_models >= slots - omitted);
            };
            build();
            build();
            OA_CHECK(parallel.model_work_counts.accepted_bands == 4);
            battle.draws.models[material].plan.linked.drawn = true;
            build();
            OA_CHECK(parallel.model_work_counts.accepted_bands == 4);
            OA_CHECK(
                parallel.model_work_counts.accepted_slots ==
                parallel.model_work_counts.candidate_slots
            );
            OA_CHECK(parallel.model_work_counts.fallback_frames == 0);
            OA_CHECK(parallel.passes.models.materials_packed > 0);
            OA_CHECK(parallel.passes.models.texels_packed > 0);
            build();
            OA_CHECK(parallel.model_work_counts.accepted_bands == 4);
            OA_CHECK(parallel.model_work_counts.fallback_frames == 0);
            OA_CHECK(parallel.passes.models.materials_packed == 0);
            OA_CHECK(parallel.passes.models.texels_packed == 0);
        }
    }
}

} // namespace
