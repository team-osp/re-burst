// sonar-override: psov3 .text:0x8027CED8 change
// Persists the player's Auto Disconnect selection to port.online.auto_disconnect (0 = 15m .. 3 = 60m, 4 = Off) while
// keeping the character save record's card_window_flags bits 10-12 updated.
#include "preburst_seam.h"

void set_auto_disconnect_option(s32 client_id, s32 value) {
    if (value < 0 || value > 4) {
        value = 4;
    }
    (void)preburst_online_set_auto_disconnect(value);
    set_saved_option_bits(client_id, value << 10, ~SAVED_OPTION_AUTO_DISCONNECT_MASK);
}
