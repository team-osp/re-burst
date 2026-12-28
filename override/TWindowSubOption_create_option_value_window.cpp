// sonar-override: psov3 .text:0x8027C884 enhancement
// Exposes the "Off" option (index 4 -> 0 seconds in auto_disconnect_time_table) in the in-game Pause -> Options ->
// Auto Disconnect checkbox window alongside the original 15/30/45/60 minute choices.
TWindowCheckBox *TWindowSubOption::create_option_value_window(s32 option) {
    s16 value;
    TWindowCheckBox *window =
        TWindowCheckBox::create(get_window_layout_position(22), &option_value_window_size, client_id);
    s32 flag;
    switch (option) {
    case GAME_OPTION_MAP_DIRECTION:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MAP_DIRECTION));
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MAP_DIRECTION_FIXED), 0);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MAP_DIRECTION_NON_FIXED), 1);
        value = get_map_direction_option(client_id);
        break;
    case GAME_OPTION_BUTTON_CONFIG:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_BUTTON_CONFIG));
        window->draw_status(TWindowSubStatusDisp::get_message_10(TEXT_MENU_BUTTON_CONFIG_L_CAMERA), 0);
        window->draw_status(TWindowSubStatusDisp::get_message_10(TEXT_MENU_BUTTON_CONFIG_R_CAMERA), 1);
        value = TWindowKeyBoardHard::get_button_config_option(client_id);
        break;
    case GAME_OPTION_CURSOR_POSITION:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_CURSOR_POSITION));
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_CURSOR_POSITION_SAVED), 0);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_CURSOR_POSITION_NON_SAVED), 1);
        value = get_cursor_position_option(client_id);
        break;
    case GAME_OPTION_RUMBLE:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_RUMBLE));
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_ON), 0);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_OFF), 1);
        flag = TWindowKeyBoardHard::get_rumble_option(client_id);
        vibration = flag;
        value = (s16)flag;
        break;
    case GAME_OPTION_MESSAGE_SPEED:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MESSAGE_SPEED));
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MESSAGE_SPEED_SLOW), 0);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MESSAGE_SPEED_NORMAL), 1);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MESSAGE_SPEED_FAST), 2);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_MESSAGE_SPEED_VERY_FAST), 3);
        value = TWindowSubStatusDisp::get_message_speed_option(client_id);
        break;
    case GAME_OPTION_AUTO_DISCONNECT:
        window->ensure_status_display(TWindowSubStatusDisp::get_message_10(TEXT_MENU_AUTO_DISCONNECT));
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_AUTO_DISCONNECT_15_MINUTES), 0);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_AUTO_DISCONNECT_30_MINUTES), 1);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_AUTO_DISCONNECT_45_MINUTES), 2);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_AUTO_DISCONNECT_60_MINUTES), 3);
        window->dispatch_without_flags(TWindowSubStatusDisp::get_message_10(TEXT_MENU_OFF), 4);
        value = get_auto_disconnect_option(client_id);
        break;
    }
    window->set_selected_index(value);
    window->set_flag70_bit10();
    window->set_depth(get_main_menu_layer_depth(parent, 1));
    return window;
}
