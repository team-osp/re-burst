// sonar-override: psov3 .text:0x801E945C portability
// Reads the six camera position and target floats from consecutive quest VM registers instead of casting
// qst_registers + idx to Vec *, since QuestValue is 8 bytes on a 64-bit host (4 on the console).
void qst_op_fleti_fixed_camera() {
    const QuestValue *reg = qst_registers + qst_args[0].i;
    Vec a;
    Vec b;
    a.x = reg[0].f;
    a.y = reg[1].f;
    a.z = reg[2].f;
    b.x = reg[3].f;
    b.y = reg[4].f;
    b.z = reg[5].f;
    set_fixed_camera_override(&a, &b);
}
