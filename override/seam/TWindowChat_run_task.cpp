// sonar-override: psov3 .text:0x80247AB0 seam
// Advances the pso-rewritten keyboard chat bar (seam/chat_bar.cpp) on each gameplay tick and tracks whether the
// original controller/soft-keyboard TWindowChat is open so real keyboard input routes cleanly without conflict.
#include "preburst_seam.h"

void TWindowChat::run_task() {
    preburst_chat_tick(this->is_chat_in_use() != 0 ? 1 : 0);
    if (this->is_suspended()) {
        return;
    }
    if (this->has_submission()) {
        return;
    }
    if (this->is_input_cancelled()) {
        return;
    }
    this->handle_input_window_buttons();
    this->update_input_window();
    if (composer->has_text()) {
        flags |= FLAG_HAS_TEXT;
        return;
    }
    flags &= ~FLAG_HAS_TEXT;
}
