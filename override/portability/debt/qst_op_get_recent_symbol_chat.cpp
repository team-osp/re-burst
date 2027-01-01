// sonar-override: psov3 .text:0x801E6DC4 portability
// Unpacks SymbolChatPayload into one big-endian 32-bit word per quest VM register instead of memcpy'ing sizeof(buf)
// over QuestValue[idx..], since QuestValue is 8 bytes on a 64-bit host (4 on the console) and buf's integer fields
// are in host byte order.
void qst_op_get_recent_symbol_chat() {
    SymbolChatPayload buf;
    u8 idx;
    idx = (u8)qst_args[1].i;
    send_slot_entity_or_local((u16)qst_args[0].i, &buf);
    QuestValue *reg = &qst_registers[idx];
    s32 i;
    (reg++)->i = buf.appearance;
    for (i = 0; i < ARRAY_COUNT(buf.object_parts); i += 2) {
        (reg++)->i = ((u32)buf.object_parts[i] << 16) | buf.object_parts[i + 1];
    }
    for (i = 0; i < ARRAY_COUNT(buf.parts); i++) {
        const SymbolChatPart &part = buf.parts[i];
        (reg++)->i = ((u32)(u8)part.id << 24) | ((u32)part.x << 16) | ((u32)part.y << 8) | part.flags;
    }
}
