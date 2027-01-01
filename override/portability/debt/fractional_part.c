// sonar-override: psov3 .text:0x803D6308 portability
// BinomialCoefficient.c defines classify_float and split_float with bare C99 `inline` (no `static` or `extern`),
// which emits no out-of-line symbol when a compiler declines to inline (e.g. Dreamcast SH-4 -Os or host -O0).
// Inline the same body directly in fractional_part until pso-decomp marks those helpers `static inline`.
f32 fractional_part(f32 x) {
    float frac;
    s32 i;
    int exp = *(int *)&x & 0x7f800000;
    if (exp == 0x7f800000) {
        if ((*(int *)&x & 0x7fffff) != 0) {
            fractional_part_whole = x;
            return x;
        }
        fractional_part_whole = x;
        return 0.0f;
    }
    if (exp == 0) {
        if ((*(int *)&x & 0x7fffff) != 0) {
            fractional_part_whole = 0.0f;
            return x;
        }
        fractional_part_whole = x;
        return x;
    }
    i = (s32)x;
    frac = x - (float)i;
    if (*(int *)&frac == 0 || exp >= 0x4b800000) {
        fractional_part_whole = x;
        return 0.0f;
    }
    fractional_part_whole = (float)i;
    return frac;
}
