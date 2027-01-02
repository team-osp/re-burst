// sonar-override: psov3 .text:0x801E9400 portability
// Reads the three camera position floats from consecutive quest VM registers instead of casting
// qst_registers + idx to Vec *, since QuestValue is 8 bytes on a 64-bit host (4 on the console).
void qst_op_fleti_locked_camera(void) {
    const QuestValue *reg = qst_registers + qst_args[1].i;
    Vec v;
    v.x = reg[0].f;
    v.y = reg[1].f;
    v.z = reg[2].f;
    set_locked_camera_override(&v, qst_args[0].i);
}
