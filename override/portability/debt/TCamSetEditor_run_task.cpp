// sonar-override: psov3 .text:0x8006C964 portability
// Materializes the Vec returned by get_demo_camera_position() in a local variable before taking its address instead
// of taking the address of an rvalue cast, which standard C++ (and Clang) rejects.
#pragma push
#pragma fp_contract on

void TCamSetEditor::run_task() {
    Vec focus = { 0.0f, 0.0f, 0.0f };
    ControllerInputContext *pad = &controller_input_state.controllers[2];
    s16 stick_x = controller_input_state.controllers[2].stick_x;
    s16 stick_y = controller_input_state.controllers[2].stick_y;
    f32 radius;
    if (test_held_buttons_with_cstick(pad, BUTTON_Z)) {
        debug_printf_at(0xC0014, "PERS = %d", (s32)FUSED_MUL_ADD_D(ANGLE_TO_DEGREES, fov, 1.0));
        if (test_pressed_buttons_with_cstick(pad, BUTTON_L)) {
            fov += ANGLE_DEGREES(1);
        }
        if (test_pressed_buttons_with_cstick(pad, BUTTON_R)) {
            fov -= ANGLE_DEGREES(1);
        }
    }
    Vec demo_pos = get_demo_camera_position();
    VecCopy(&focus, &demo_pos);
    set_target_pos(&focus);
    if (test_held_buttons_with_cstick(pad, BUTTON_Y)) {
        if (test_held_buttons_with_cstick(pad, BUTTON_UP)) {
            distance -= 2.0f;
        }
        if (test_held_buttons_with_cstick(pad, BUTTON_DOWN)) {
            distance += 2.0f;
        }
        if (distance < 20.0f) {
            distance = 20.0f;
        }
        if (distance > 400.0f) {
            distance = 400.0f;
        }
    }
    if (test_held_buttons_with_cstick(pad, BUTTON_X)) {
        yaw += stick_x * 3;
        pitch += stick_y * 3;
    }
    if (pitch > 0x3800) {
        pitch = 0x3800;
    }
    if (pitch < -0x3800) {
        pitch = -0x3800;
    }
    radius = distance * cos_table_lookup(pitch);
    position.x = __fmadds(radius, sin_table_lookup(yaw), target.x);
    position.y = __fnmsubs(distance, sin_table_lookup(pitch), target.y);
    position.z = __fmadds(radius, cos_table_lookup(yaw), target.z);
}

#pragma pop
