// sonar-override: psov3 .text:0x80236EE8 portability
// Initializes local `kind` for ATTACK_KIND_REVIVE (the original leaves it unset before passing it to
// classify_distance_band and switching on it) so host builds and sanitizers do not read an uninitialized local.
void TTecPlayerInfluence::spawn_support_tec_range_effect() {
    s16 kind;
    Vec pos;
    s32 i;
    u32 distanceBand;
    TObjPlayer *player;
    s32 j;
    s32 k;
    if (show_effects == 0) {
        return;
    }
    if (sourceId >= 4) {
        return;
    }
    player = get_player_by_client_id(sourceId);
    if (player == NULL) {
        return;
    }
    {
        VecCopy(&pos, &player->position);
        switch (params.effect_kind) {
        case ATTACK_KIND_REVIVE:
            kind = TECHNIQUE_REVERSER;
            break;
        case ATTACK_KIND_HEAL:
            kind = TECHNIQUE_RESTA;
            break;
        case ATTACK_KIND_ANTI:
            kind = TECHNIQUE_ANTI;
            break;
        case ATTACK_KIND_SHIFTA:
            kind = TECHNIQUE_SHIFTA;
            break;
        case ATTACK_KIND_DEBAND:
            kind = TECHNIQUE_DEBAND;
            break;
        default:
            kind = TECHNIQUE_RESTA;
            break;
        }
        distanceBand = TTecCtrl::classify_distance_band(kind, level, sourceId);
        {
            SupportEffectParticles fx = { { NULL, NULL, NULL } };
            fx.w[0] = spawn_particle_effect(&pos, support_tec_range_effect_id_table[distanceBand]);
            if (distanceBand == 3) {
                fx.w[1] = spawn_particle_effect(&pos, 498);
                fx.w[2] = spawn_particle_effect(&pos, 413);
            }
            switch (kind) {
            case TECHNIQUE_RYUKER:
                break;
            case TECHNIQUE_ANTI:
                for (i = 0; i < ARRAY_COUNT(fx.w); i++) {
                    if (fx.w[i] != NULL) {
                        fx.w[i]->set_tint_color(0xFF4DFF99);
                    }
                }
                break;
            case TECHNIQUE_SHIFTA:
                for (j = 0; j < ARRAY_COUNT(fx.w); j++) {
                    if (fx.w[j] != NULL) {
                        fx.w[j]->set_tint_color(0xFFFF9999);
                    }
                }
                break;
            case TECHNIQUE_DEBAND:
                for (k = 0; k < ARRAY_COUNT(fx.w); k++) {
                    if (fx.w[k] != NULL) {
                        fx.w[k]->set_tint_color(0xFF337FFF);
                    }
                }
                break;
            }
        }
    }
}
