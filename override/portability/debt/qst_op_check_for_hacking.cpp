// sonar-override: psov3 .text:0x801E9DEC portability
// Omits the fixed Dreamcast RAM scan at (u32 *)0x8C007220, which faults on host address spaces, while keeping the
// remaining quest hack-check flags intact.
void qst_op_check_for_hacking(u8 out) {
    TObjPlayer *player;
    qst_registers[out].i = 0;
    if (quest_hack_check_a_stub() == 1) {
        qst_registers[out].i |= 2;
    }
    if (quest_hack_check_b_stub() == 1) {
        qst_registers[out].i |= 4;
    }
    if (get_drop_flag() == 1) {
        qst_registers[out].i |= 8;
    }
    player = get_player_by_client_id(local_client_id);
    if (player != NULL && static_cast<u32>(player->pending_actions.get_bits()) != 0) {
        qst_registers[out].i |= 0x10;
    }
}
