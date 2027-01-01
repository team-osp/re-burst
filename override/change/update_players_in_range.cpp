// sonar-override: psov3 .text:0x80307BE8 change
// Online split-screen: check warp-pad proximity only for local seats so remote players in other areas cannot block
// local split-screen floor warps.
#include "online_split.h"

void WarpPartyCheck::update_players_in_range() {
    TObjPlayer *player;
    s32 i;
    all_in_range = 1;
    any_in_range = 0;
    in_range_mask = 0;
    if (win != NULL) {
        if (online_split_is_in_game()) {
            const s32 count = online_split_seat_count();
            for (i = 0; i < 4; i++) {
                player = NULL;
                if (i < count) {
                    const s32 cid = online_split_seat_to_client(i);
                    if (cid >= 0) {
                        player = get_player_by_client_id(cid);
                    }
                }
                if (player != NULL) {
                    if ((get_current_floor() == player->get_floor()) &&
                        (xz_distance_squared(&player->position, &center) <= radius_sq)) {
                        win->advance_matching_entries(1, i);
                        in_range_mask |= 1 << i;
                        any_in_range = 1;
                    } else {
                        win->advance_matching_entries(0, i);
                        in_range_mask &= ~(1 << i);
                        all_in_range = 0;
                    }
                } else {
                    win->advance_matching_entries(0, i);
                }
            }
        } else {
            i = 0;
            do {
                player = get_player_by_client_id(i);
                if (player != NULL) {
                    if ((get_current_floor() == player->get_floor()) &&
                        (xz_distance_squared(&player->position, &center) <= radius_sq)) {
                        win->advance_matching_entries(1, i);
                        in_range_mask |= 1 << i;
                        any_in_range = 1;
                    } else {
                        win->advance_matching_entries(0, i);
                        in_range_mask &= ~(1 << i);
                        all_in_range = 0;
                    }
                } else {
                    win->advance_matching_entries(0, i);
                }
                i += 1;
            } while (i < 4);
        }
    }
    if (all_in_range == 0) {
        confirmed_mask = in_range_mask;
    }
}
