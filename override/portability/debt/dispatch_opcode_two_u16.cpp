// sonar-override: psov3 .text:0x80208694 portability
// Calls two-operand wave-event actions (wave_event_spawn_objects, wave_event_link_objects, relink_objects) through
// their real void (*)(s16, s16) signature instead of WaveEventU16U16Action (void (*)(u16, u16)), avoiding indirect
// call type-mismatch UB under sanitizers.
void dispatch_opcode_two_u16(u8 opcode) {
    typedef void (*WaveEventS16S16Action)(s16, s16);
    WaveEventS16S16Action action = (WaveEventS16S16Action)wave_event_action_table[opcode].action;
    s16 a = (s16)read_stream_u16();
    action(a, (s16)read_stream_u16());
}
