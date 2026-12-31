// sonar-override: psov3 .text:0x801F3124 portability
// On the big-endian GameCube, bswap_16((u16 *)&h->quest_number) swaps the adjacent quest_number and episode bytes so
// h->quest_number holds h->episode afterward. On a little-endian host bswap_16 is a no-op, so read h->episode directly
// for qst_statistic_id to match the console's value.
#include "ByteOrder.h"

void init_quest_script_context(QuestBinHeader *h, QuestVmContext *c) {
    u32 n;
    u32 i;
    bswap_32(&h->code_offset);
    bswap_32(&h->function_table_offset);
    bswap_32(&h->size);
    bswap_16(&h->unused[0]);
    bswap_16(&h->unused[1]);
    bswap_16((u16 *)&h->quest_number);
#if PSO_LITTLE_ENDIAN
    qst_statistic_id = h->episode;
#else
    qst_statistic_id = h->quest_number;
#endif
    c->code = (u8 *)h + h->code_offset;
    c->function_table = (s32 *)((u8 *)h + h->function_table_offset);
    c->registers = (QuestValue *)((u8 *)h + h->size);
    c->message_window = NULL;
    c->list_window = NULL;
    c->result_register = 0;
    c->call_stack_depth = 0;
    c->pc = 0;
    c->pad_24 = 0;
    c->pad_28 = 0;
    c->arg_count = 0;
    memset(c->args, 0, sizeof(c->args));
    memset(c->registers, 0, QUEST_REGISTER_COUNT * sizeof(QuestValue));
    memset(c->call_stack, 0, sizeof(c->call_stack));
    n = (h->size - h->function_table_offset) / 4;
    for (i = 0; i < n; i++) {
        bswap_32((u32 *)&c->function_table[i]);
    }
    TLobby__data_805D5EA8 = 0;
    TLobby__data_805D5EA9 = 0;
    TLobby__data_805D5EAA = 0;
    TLobby__data_805D5EAC = 0;
    c->item_name_entry = NULL;
    c->item_name_select = NULL;
    c->item_ok_window = NULL;
    c->pack_select_window = NULL;
    c->pack_select_help_window = NULL;
    c->statistic_arg1 = 0;
    c->statistic_arg2 = 0;
}
