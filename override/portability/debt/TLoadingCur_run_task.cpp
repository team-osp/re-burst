// sonar-override: psov3 .text:0x8001CD90 portability
// Materializes the Vec returned by calc_loading_cursor_pos() in a local variable before taking its address instead of
// taking the address of an rvalue cast, which standard C++ (and Clang) rejects.
#pragma push
#pragma fp_contract on

void TLoadingCur::run_task() {
    f32 x = 0.0f;
    f32 y = x;
    u32 flags;
    ControllerInputContext *p;
    f32 z;
    FUSED_ADD_TO(x, 0.0078125f, (f32)controller_input_state.controllers[0].stick_x);
    FUSED_SUB_FROM(y, 0.0078125f, (f32)controller_input_state.controllers[0].stick_y);
    FUSED_ADD_TO(x, 0.0078125f, (f32)controller_input_state.controllers[0].cstick_x);
    FUSED_SUB_FROM(y, 0.0078125f, (f32)controller_input_state.controllers[0].cstick_y);
    flags = controller_input_state.controllers[0].buttons;
    if (flags & BUTTON_UP) {
        y += 1.0f;
    }
    if (flags & BUTTON_DOWN) {
        y -= 1.0f;
    }
    if (flags & BUTTON_RIGHT) {
        x += 1.0f;
    }
    if (flags & BUTTON_LEFT) {
        x -= 1.0f;
    }
    p = &controller_input_state.keyboard;
    if (test_held_buttons_with_sticks(p, BUTTON_UP)) {
        y += 1.0f;
    }
    if (test_held_buttons_with_sticks(p, BUTTON_DOWN)) {
        y -= 1.0f;
    }
    if (test_held_buttons_with_sticks(p, BUTTON_RIGHT)) {
        x += 1.0f;
    }
    if (test_held_buttons_with_sticks(p, BUTTON_LEFT)) {
        x -= 1.0f;
    }
    velocity.x = __fmadds(0.51f, x, velocity.x);
    velocity.y = __fmadds(0.51f, y, velocity.y);
    velocity.z += (z = 0.0f);
    offset.x += velocity.x;
    offset.y += velocity.y;
    offset.z += velocity.z;
    velocity.x *= 0.9f;
    velocity.y *= 0.9f;
    velocity.z *= 0.9f;
    Vec cursor_pos = calc_loading_cursor_pos();
    VecCopy(&anchor, &cursor_pos);
    update_camera_facing_offset();
    if (x != 0.0f || y != 0.0f) {
        if (is_split_screen()) {
            play_persistent_sound(0x53C10, this, &pos, 0, 1);
        } else {
            play_persistent_sound(0x53C10, this, &pos, 0, 0);
        }
    }
}

#pragma pop
