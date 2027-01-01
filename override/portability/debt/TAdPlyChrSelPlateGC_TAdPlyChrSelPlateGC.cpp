// sonar-override: psov3 .text:0x802C5040 portability
// The character select's plates. The four static ChrSelPlateLayout tables initialize RgbaBytes positionally
// ({ 0xDD, 0x90, 0x48, 0x00 } etc.), which on little-endian hosts fills { a, b, g, r } in declaration order
// instead of { r, g, b, a } and draws the plates blue instead of orange. Read the four layout bytes in
// console order (r, g, b, a) into active_color's named channels. Everything else is the game's.
TAdPlyChrSelPlateGC::TAdPlyChrSelPlateGC(TObject *parent, ChrSelPlateLayout *layout) : TObject(parent) {
    s32 i;
    const u8 *c = reinterpret_cast<const u8 *>(&layout->color);
    m_name = name;
    settings = layout->settings;
    animation_frame = -1;
    plate_count = 0;
    for (i = 0; i < ARRAY_COUNT(plate_shown); i++) {
        plate_shown[i] = 0;
        plate_progress[i] = 0.0f;
        plate_color[i].r = 0;
        plate_color[i].g = 0;
        plate_color[i].b = 0;
        plate_color[i].a = 0;
    }
    plate_size = layout->size;
    active_color.r = c[0];
    active_color.g = c[1];
    active_color.b = c[2];
    active_color.a = c[3];
}
