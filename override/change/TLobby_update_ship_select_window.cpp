// sonar-override: psov3 .text:0x801391BC change
// Online split-screen: mirror P1's in-lobby Ship transfer onto companion seats.
#include "online_split.h"

void TLobby::update_ship_select_window() {
    s32 idx;
    if (selection_list_window != NULL) {
        if (selection_list_window->is_decided()) {
            idx = selection_list_window->get_cursor_value();
            selection_list_window->close();
            selection_list_window = NULL;
            online_split_record_dir_action(&protocol_instance->m_game_entries[idx], idx, "ShipJump",
                                           CMD_A0_SHIP_LIST);
            protocol_instance->SndAction(protocol_instance->m_game_entries[idx], "ShipJump", "");
            wait_for_action_reply();
            return;
        }
        if (controller_input_state.sources[0]->pressed & BUTTON_X) {
            idx = selection_list_window->get_cursor_value();
            protocol_instance->SndInfo(protocol_instance->m_game_entries[idx].tag);
        }
    }
}
