// sonar-override: psov3 .text:0x802473C8 change
// The console reads the C stick as a second D-pad here, so the free camera (port.input.free_camera) sent the saved quick
// chats as it turned. With it on, only the D-pad sends them; with it off, this is the console's.
#include "preburst_seam.h"

namespace {
s32 quick_chat_pressed(ControllerInputContext *pad, s32 mask) {
    if (preburst_free_camera_enabled()) {
        return (pad->pressed_with_sticks & mask) != 0;
    }
    return test_pressed_buttons_with_cstick(pad, mask);
}
} // namespace

void TWindowChat::handle_dpad_shortcuts() {
    ControllerInputContext *pad;
    if (flags & FLAG_DPAD_SHORTCUTS_OFF) {
        return;
    }
    pad = &controller_input_state.controllers[0];
    if (!quick_chat_pressed(pad, BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT)) {
        return;
    }
    TObjPlayer *player = get_player_by_client_id(local_client_id);
    if (player == NULL) {
        return;
    }
    if (player->is_controls_locked()) {
        return;
    }
    if (!test_held_buttons_with_cstick(pad, get_palette_button(local_client_id))) {
        if (quick_chat_pressed(pad, BUTTON_UP)) {
            send_chat_shortcut(CHAT_SHORTCUT_UP);
        }
        if (quick_chat_pressed(pad, BUTTON_DOWN)) {
            send_chat_shortcut(CHAT_SHORTCUT_DOWN);
        }
        if (quick_chat_pressed(pad, BUTTON_RIGHT)) {
            send_chat_shortcut(CHAT_SHORTCUT_RIGHT);
        }
        if (quick_chat_pressed(pad, BUTTON_LEFT)) {
            send_chat_shortcut(CHAT_SHORTCUT_LEFT);
        }
    } else {
        if (quick_chat_pressed(pad, BUTTON_UP)) {
            send_chat_shortcut(CHAT_SHORTCUT_CONTROL_UP);
        }
        if (quick_chat_pressed(pad, BUTTON_DOWN)) {
            send_chat_shortcut(CHAT_SHORTCUT_CONTROL_DOWN);
        }
        if (quick_chat_pressed(pad, BUTTON_RIGHT)) {
            send_chat_shortcut(CHAT_SHORTCUT_CONTROL_RIGHT);
        }
        if (quick_chat_pressed(pad, BUTTON_LEFT)) {
            send_chat_shortcut(CHAT_SHORTCUT_CONTROL_LEFT);
        }
    }
}
