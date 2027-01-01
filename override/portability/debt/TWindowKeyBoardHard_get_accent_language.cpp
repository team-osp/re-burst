// sonar-override: psov3 .text:0x8025F21C portability
// Returns a defined default language index (3, Japanese/none) past the switch over current_language so host builds
// under -Werror=return-type compile cleanly and cannot fall off a non-void function.
s32 TWindowKeyBoardHard::get_accent_language() {
    if (input_flags & INPUT_FLAG_ASCII_ONLY) {
        return 3;
    }
    switch (current_language) {
    case LANGUAGE_ENGLISH:
    case LANGUAGE_FRENCH:
        return 0;
    case LANGUAGE_SPANISH:
        return 1;
    case LANGUAGE_GERMAN:
        return 2;
    case LANGUAGE_JAPANESE:
        return 3;
    }
    return 3;
}
