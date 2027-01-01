// sonar-override: psov3 .text:0x801A51F0 change
// Reads the port's online auto-disconnect setting (port.online.auto_disconnect, defaulting to Off = 4 / 0 seconds)
// instead of bits 10-12 of the character save record (which defaulted to 0 = 15 minutes on console).
#include "preburst_seam.h"

s32 get_auto_disconnect_option(u32 client) {
    (void)client;
    return preburst_online_get_auto_disconnect();
}
