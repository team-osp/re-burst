// sonar-override: psov3 .text:0x801E4464 change
// Online split-screen: route leader-targeted 0x62 subcommands through the owning seat's TProtocol.
#include "online_split.h"

void send_subcommand_to_leader(game_subcommand *cmd) {
    s32 size;

    size = cmd->size * 4;
    if (get_main_phase() == MAIN_PHASE_OFFLINE_GAME) {
        dispatching_own_subcommand = 1;
        dispatch_6x_subcommand(cmd);
        dispatching_own_subcommand = 0;
        return;
    }
    game_command_header *packet = reinterpret_cast<game_command_header *>(cmd);
    int sender_seat = 0;
    TProtocol *proto = online_split_resolve_outbound_protocol(packet, size, &sender_seat);
    if (proto != NULL) {
        proto->SndPsoData2(designated_client_id, *packet, size);
    }
}
