// sonar-override: psov3 .text:0x800F53E8 portability
// The breakup model's address goes to TBreakUpMdlData as an address (saddr) in place of a long, which has 32 bits on
// Windows and cut it: Episode 2's floors 5 to 9 crashed as they loaded. The host64 pass writes the motion's cast that
// way too, but leaves the model's alone, as it is written (long)(saddr). Retired when the decompilation writes one
// cast there.
void TObjEneMe3Stelth::load_shared_resources() {
    s32 i;
    const NJS_TEXLIST *src;
    s32 n;
    StelthBehaviorParams *d;
    NJS_OBJECT *m;
    NJS_CNK_MODEL *q;
    NJS_MOTION *motion;

    me3_stelth_zero_vector[0] = 0.0f;
    me3_stelth_zero_vector[1] = 0.0f;
    me3_stelth_zero_vector[2] = 0.0f;
    if (is_split_screen()) {
        me3_stelth_bml_resource = load_enemy_bml_resource(&me3_stelth_bml_resource_desc);
    } else {
        me3_stelth_bml_resource = load_enemy_bml_resource(&stelth_bml_resource_desc);
    }
    src = me3_stelth_bml_resource->models->texlist;
    n = src->nbTexture;
    me3_stelth_alternate_texture_list.nbTexture = n;
    me3_stelth_alternate_texture_list.textures = new NJS_TEXNAME[n];
    for (i = 0; i < n; i++) {
        copy_ginja_texture_entry(&me3_stelth_alternate_texture_list.textures[i], &src->textures[i]);
    }
    for (i = 0; i < 3; i++) {
        me3_stelth_alternate_texture_list.textures[i].texture =
            me3_stelth_alternate_texture_list.textures[i + 3].texture;
    }
    for (i = 0; i < 2; i++) {
        stelth_stats_params[i] = get_battle_stats_params(stelth_stats_param_ids[i]);
    }
    for (i = 0; i < 2; i++) {
        stelth_attack_params[i] = get_battle_attack_params(stelth_attack_param_ids[i]);
    }
    for (i = 0; i < 2; i++) {
        stelth_resistance_params[i] = get_battle_resistance_params(stelth_resistance_param_ids[i]);
    }
    for (i = 0; i < 2; i++) {
        stelth_movement_params[i] = (StelthBehaviorParams *)get_battle_movement_params(stelth_movement_param_ids[i]);
    }
    d = stelth_movement_params[0];
    set_slot_min_clamped_value(7, d->sword_motion_speed);
    set_slot_min_clamped_value(4, d->damage_motion_speed);
    me3_stelth_render_node_index = 0;
    me3_stelth_body_node_position[0] = 0.0f;
    me3_stelth_body_node_position[1] = 0.0f;
    me3_stelth_body_node_position[2] = 0.0f;
    m = me3_stelth_bml_resource->models->model;
    q = find_model_node(m, 9)->chunk_model;
    if (q != NULL) {
        me3_stelth_material_color_pointers[0] = (u32 *)(q->polygon_list + 2);
    } else {
        me3_stelth_material_color_pointers[0] = 0;
    }
    q = find_model_node(m, 13)->chunk_model;
    if (q != NULL) {
        me3_stelth_material_color_pointers[1] = (u32 *)(q->polygon_list + 2);
    } else {
        me3_stelth_material_color_pointers[1] = 0;
    }
    q = find_model_node(m, 38)->chunk_model;
    if (q != NULL) {
        me3_stelth_material_color_pointers[2] = (u32 *)(q->polygon_list + 2);
    } else {
        me3_stelth_material_color_pointers[2] = 0;
    }
    motion = me3_stelth_bml_resource->motions[me3_stelth_animation_descriptors[5].motion].motion;
    if (is_split_screen()) {
        me3_stelth_breakup_model =
            new TBreakUpMdlData(me3_stelth_bml_resource->models->model, motion, (f32)(motion->nbFrame - 1));
    } else {
        me3_stelth_breakup_model = new TBreakUpMdlData((saddr)me3_stelth_bml_resource->models->model,
                                                       (saddr)motion, (f32)(motion->nbFrame - 1));
    }
    {
        Vec va;
        Vec vb;
        NJS_OBJECT *mdl;
        NJS_MOTION *trail_motion;
        BmlResource *r = me3_stelth_bml_resource;
        s32 idx = me3_stelth_animation_descriptors[6].motion;
        mdl = r->models->model;
        va.x = 0.0f;
        va.y = 0.0f;
        va.z = 0.0f;
        vb.x = -10.0f;
        vb.y = 0.0f;
        vb.z = 0.0f;
        trail_motion = r->motions[idx].motion;
        me3_stelth_trail_buffer = new SampledMotionPoints(2, 16.0f, 26.0f, 0.7f);
        me3_stelth_trail_buffer->sample_node_offsets(mdl, trail_motion, 34, &va, &vb);
    }
    {
        NpcAnimationBinding a = stelth_attack_binding_desc_a;
        a.motions = me3_stelth_bml_resource->motions;
        NpcAnimationBinding b = stelth_attack_binding_desc_b;
        b.motions = me3_stelth_bml_resource->motions;
        TObjNpcEnemy::register_animated_ginja(0x2B, me3_stelth_bml_resource->models->model,
                                              me3_stelth_bml_resource->models->texlist, &a, 8.0f, 0.0f);
        TObjNpcEnemy::register_animated_ginja(0x2D, me3_stelth_bml_resource->models->model,
                                              me3_stelth_bml_resource->models->texlist, &b, 8.0f, 0.0f);
    }
}
