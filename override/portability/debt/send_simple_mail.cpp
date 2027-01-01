// sonar-override: psov3 .text:0x80225828 portability
// Copies at most sizeof(mail.name) bytes into mail.name instead of sizeof(own_card->name) - 1 (23 bytes into a
// 16-byte buffer followed by an out-of-bounds NUL write at mail.name[23]), avoiding stack corruption and ASan/fortify
// aborts while keeping the packet payload identical after mail.to_guildcard_number and mail.text are written.
void send_simple_mail(s32 target_card_id, void *message) {
    TChatMessage mail;
    GuildCardEntry *own_card;
    if (TLobby::protocol_instance != NULL) {
        own_card = TWindowSubComCard::get_own_guild_card();
        mail.tag = TLobby::protocol_instance->m_guildcard_tag;
        strncpy(mail.name, own_card->get_name(), sizeof(mail.name));
        mail.to_guildcard_number = target_card_id;
        strncpy(mail.text, (char *)message, SHORT_MAIL_TEXT_SIZE - 1);
        mail.text[SHORT_MAIL_TEXT_SIZE - 1] = 0;
        TLobby::protocol_instance->send_simple_mail(mail);
    }
}
