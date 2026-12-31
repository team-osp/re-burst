// sonar-override: psov3 .text:0x8006E310 change
// The optional free camera (port.input.free_camera, or the mouse's) also turns while an enemy is near or the player is
// frozen. The console holds its camera still then, which skipped the free camera's step and set its height back.
// With the setting off, or in a conversation's close up, it is the console's.
#include "preburst_seam.h"

void TCamZelda::run_task() {
    s32 i;
    TObjPlayer *player;
    u32 actor_flags;
    this->actor = get_player_by_client_id(actor_id);
    if (this->actor == NULL) {
        set_target(get_player_by_client_id(local_client_id));
        flags = 0;
        return;
    }
    if (!is_split_screen()) {
        TObjPlayer *local = get_player_by_client_id(local_client_id);
        if (local != NULL) {
            if (this->actor->get_floor() != local->get_floor()) {
                reset_cameras_to_actor(get_player_by_client_id(local_client_id), 0);
                for (i = 0; i < 4; i++) {
                    local = get_player_by_client_id(i);
                    if (local != NULL) {
                        local->refresh_equipment_slot();
                    }
                }
                return;
            }
            if (actor_id != local_client_id && this->actor != NULL && this->actor->is_teleported_flag_set()) {
                reset_cameras_to_actor(get_player_by_client_id(local_client_id), 0);
                for (i = 0; i < 4; i++) {
                    local = get_player_by_client_id(i);
                    if (local != NULL) {
                        local->refresh_equipment_slot();
                    }
                }
            }
        }
    }
    if (close_up != 0) {
        idle_frames = 0;
        fov = approach_angle_limited(fov, ANGLE_DEGREES(49), ANGLE_DEGREES(1));
    } else if (get_current_floor_area() == AREA_PIONEER2_EP1 || get_current_floor_area() == AREA_PIONEER2_EP2) {
        if (!is_split_screen() && !test_held_buttons_with_cstick(&controller_input_state.controllers[3], BUTTON_L)) {
            fov = approach_angle_limited(fov, ANGLE_DEGREES(77), ANGLE_DEGREES(1));
        }
    } else {
        fov = approach_angle_limited(fov, ANGLE_DEGREES(77), ANGLE_DEGREES(1));
    }
    if (get_current_floor_area() == AREA_PIONEER2_EP1 || get_current_floor_area() == AREA_PIONEER2_EP2) {
        eye_offset.y = 20.43f;
    }
    update_follow_settings();
    if (apply_override_pose() != 0) {
        end_conversation_camera();
        clear_follow_flags();
        return;
    }
    switch (state) {
    case STATE_START:
        target.x = this->actor->position.x;
        target.y = 19.8f + this->actor->position.y;
        target.z = this->actor->position.z;
        yaw = this->actor->rotation.y + ANGLE_DEGREES(180);
        state = STATE_FOLLOW;
        break;
    case STATE_FOLLOW:
        i = TCameraCtrl::get_nth_view_player_id(TCameraCtrl::get_camera_no());
        player = get_player_by_client_id(i);
        if ((player != NULL && !player->is_controls_locked()) || TWindowCtrl::is_short_list_open() == 1) {
            i = get_camera_reset_button(i);
            if ((test_pressed_buttons_with_cstick(&controller_input_state.controllers[player->get_controller_port()],
                                                  i) &&
                 close_up == 0) ||
                recenter_requested != 0) {
                recenter_requested = 0;
                yaw = this->actor->rotation.y + ANGLE_DEGREES(180);
            }
        }
        if (is_manual_camera_held()) {
            idle_frames = 0;
            update_manual_camera();
        } else {
            actor_flags = this->actor->actorFlags;
            if ((actor_flags & ACTOR_FLAG_TARGET_NEAR) || (actor_flags & ACTOR_STATUS_FREEZE)) {
                idle_frames = 0;
                if (close_up == 0 && (preburst_free_camera_enabled() ||
                                      (preburst_mouse_controls_enabled() && !is_split_screen()))) {
                    update_follow_motion_state();
                }
            } else if (actor_flags & ACTOR_FLAG_DEAD) {
                idle_frames = 0;
                rotate_heading_by_stick();
            } else {
                update_follow_motion_state();
            }
        }
        calc_follow_position();
        compute_follow_target();
        break;
    }
    clear_follow_flags();
}
