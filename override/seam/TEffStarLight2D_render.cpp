// sonar-override: psov3 .text:0x800850CC seam
// A star light's trail: its points are places the game projected (project_world_to_screen, TEffStarLight2D's run_task)
// and its segments are strips of the game's 2D between them (draw_segment). It is marked as drawn over the scene
// (seam/screen.c, preburst_draw_kind), as the particles' sprites are
// (override/TParticleBallistic_draw_sprite_quad.cpp), so on a display of another shape it stays where it was projected,
// at the scene's size, not placed as the game's 2D, centered and at the UI scale. Nothing retires it: it is the star
// light's seam.
#include "preburst_seam.h"

void TEffStarLight2D::render() {
    const int32_t kind_was = preburst_draw_kind(PREBURST_KIND_OVER_SCENE);
    s32 index = 0;
    TEffStarLightChild *next;
    TEffStarLightChild *child;
    TObject *node;
    for (node = m_down; node != NULL; node = node->m_next) {
        if (node != NULL && node->m_next != NULL) {
            child = (TEffStarLightChild *)node;
            next = (TEffStarLightChild *)node->m_next;
            if (child->all_parents_unqueued_for_destruction() && next->all_parents_unqueued_for_destruction()) {
                draw_segment(&child->edges[0], &child->edges[1], &next->edges[1], &next->edges[0], index);
                index++;
            }
        }
    }
    preburst_draw_kind(kind_was);
    set_default_alpha_blend();
}
