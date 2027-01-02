// sonar-override: psov3 .text:0x80139104 change
// Online split-screen: mirror P1's in-lobby Block transfer onto companion seats.
#include "online_split.h"

void TLobby::update_block_jump_list() {
    s32 idx;
    if (selection_list_window != NULL) {
        if (selection_list_window->is_decided()) {
            idx = selection_list_window->get_cursor_value();
            selection_list_window->close();
            selection_list_window = NULL;
            online_split_record_dir_action(&protocol_instance->m_game_entries[idx], idx, "BlockJump",
                                           CMD_A1_BLOCK_LIST);
            protocol_instance->SndAction(protocol_instance->m_game_entries[idx], "BlockJump", "");
            wait_for_action_reply();
            return;
        }
        if (controller_input_state.sources[0]->pressed & BUTTON_X) {
            idx = selection_list_window->get_cursor_value();
            protocol_instance->SndInfo(protocol_instance->m_game_entries[idx].tag);
        }
    }
}
