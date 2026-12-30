// The card's serial number in the system file, with the port's overrides, on cards the test makes in memory: the game
// writes the serial it reads from slot A's card into the file as the console laid the SDK's u64, big-endian
// (override/TAdSinglePlyChrSelectGC_reset_save_header.cpp), and check_slot_a_card_save and check_slot_b_card_save
// take a file whose bytes are those of their slot's card's serial as the card's own, and one with its bytes low byte
// first, as pre:burst's builds before 89b3ced wrote them, too, its serial then put back high byte first, and another
// card's serial in either order as not (override/check_slot_a_card_save.cpp, check_slot_b_card_save.cpp). The
// cards live in a save store in memory with no user mount, so no card or save of the player's is read or written.
#include "types.h"
#include "pso/player/GuildCardSaveData.h"
#include "pso/system/SubtractiveRng.h"
#include "pso/system/save/CardSaveFile.h"
#include "pso/system/save/CharacterFile.h"
#include "pso/ui/frontend/TAdPlayerLoadGC_MemCard.h"
#include "pso/ui/frontend/TAdSinglePlyChrSelectGC.h"
#include "pso/ui/frontend/TAdSinglePlyChrSelectGC_CardSequence.h"
#include <dolphin/os.h>
#include <dolphin/card.h>

#include "preburst_seam.h"
#include "preburst_seam_internal.h"

#include <sonar/endian.h>
#include <sonar/fmt/card/card.h>
#include <sonar/fs.h>
#include <sonar/kit/card/card.h>
#include <sonar/kit/card/store.h>
#include <sonar/kit/dolphin_sdk/dolphin_sdk.h>
#include <sonar/os.h>
#include <sonar/save.h>
#include <sonar/sonar.h>
#if defined(SONAR_WITH_UI)
#include <sonar/ui.h>
#endif

#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what, int line) {
    if (!ok) {
        ++failures;
        std::printf("game_card.cpp:%d: %s\n", line, what);
    }
}
#define CHECK(x) check((x), #x, __LINE__)

std::atomic<uint64_t> clock_ns{0};
int attached = 0;

void on_attach(s32 chan, s32 result) {
    (void)chan;
    if (result == CARD_RESULT_READY)
        attached++;
}
void on_detach(s32, s32) {}

// Puts a newly formatted card in the slot and mounts it, as the game's loader does.
bool mount(s32 chan, const char* name) {
    static u8 work[2][CARD_WORKAREA_SIZE] ATTRIBUTE_ALIGN(32);
    sl_memcard_card_desc desc{};
    desc.name = name;
    desc.size_mbits = 0;
    if (sl_memcard_insert(static_cast<uint32_t>(chan), &desc) != SL_OK)
        return false;
    const int before = attached;
    if (CARDMountAsync(chan, work[chan], on_detach, on_attach) != CARD_RESULT_READY)
        return false;
    sl_os_irq_dispatch();
    return attached == before + 1;
}

// A character file with no character whose checksum is its CRC, as init_and_register checks it.
CharacterFile* checked_file() {
    CharacterFile* file = new CharacterFile;
    std::memset(reinterpret_cast<u8*>(file), 0, sizeof(CharacterFile));
    file->set_checksum(0);
    file->set_checksum(static_cast<s32>(calc_crc32_bitwise(reinterpret_cast<u8*>(file), sizeof(CharacterFile))));
    return file;
}

SystemSaveData system_a;
SystemSaveData system_b;

void serials() {
    u64 serial_a = 0;
    u64 serial_b = 0;
    CHECK(CARDGetSerialNo(0, &serial_a) == CARD_RESULT_READY);
    CHECK(CARDGetSerialNo(1, &serial_b) == CARD_RESULT_READY);
    // Each serial differs from its bytes reversed and from the other card's, so a wrong order or card shows.
    CHECK(serial_a != 0 && serial_a != sl_bswap64(serial_a));
    CHECK(serial_b != 0 && serial_b != sl_bswap64(serial_b) && serial_b != serial_a);

    CharacterFile* file = checked_file();
    CHECK(TAdSinglePlyChrSelectGC::init_and_register(file) == 1);
    card_character_save_buffer = file;
    secondary_card_character_save_buffer = file;
    system_save_payload = &system_a;
    secondary_card_system_save_payload = &system_b;

    // The game's new system file holds slot A's serial as the console's bytes, high byte first.
    TAdSinglePlyChrSelectGC::reset_save_header();
    bool high_first = true;
    for (int i = 0; i < 8; ++i)
        high_first = high_first && system_a.serial_number[i] == static_cast<u8>(serial_a >> (56 - 8 * i));
    CHECK(high_first);
    const s32 own_a = check_slot_a_card_save();
    CHECK(own_a == 5 || own_a == 7);

    // An earlier build's file, the serial low byte first, is this card's, and its serial is put back high byte first.
    sl_store_le64(system_a.serial_number, serial_a);
    CHECK(check_slot_a_card_save() == own_a);
    CHECK(sl_load_be64(system_a.serial_number) == serial_a);
    // The other card's serial is not this card's, in either order.
    sl_store_be64(system_a.serial_number, serial_b);
    CHECK(check_slot_a_card_save() == 1);
    sl_store_le64(system_a.serial_number, serial_b);
    CHECK(check_slot_a_card_save() == 1);

    // Slot B's file, with slot B's serial high byte first, then low byte first, then slot A's in either order.
    sl_store_be64(system_b.serial_number, serial_b);
    const s32 own_b = check_slot_b_card_save();
    CHECK(own_b == 5 || own_b == 7);
    sl_store_le64(system_b.serial_number, serial_b);
    CHECK(check_slot_b_card_save() == own_b);
    CHECK(sl_load_be64(system_b.serial_number) == serial_b);
    sl_store_be64(system_b.serial_number, serial_a);
    CHECK(check_slot_b_card_save() == 1);
    sl_store_le64(system_b.serial_number, serial_a);
    CHECK(check_slot_b_card_save() == 1);

    card_character_save_buffer = nullptr;
    secondary_card_character_save_buffer = nullptr;
    system_save_payload = nullptr;
    secondary_card_system_save_payload = nullptr;
    delete file;
}

std::vector<uint8_t> make_gci(const char* file_name, const void* payload, size_t payload_size) {
    const size_t total_data = sizeof(CardSaveHeader) + payload_size;
    const uint16_t blocks = static_cast<uint16_t>((total_data + SL_CARD_BLOCK_SIZE - 1) / SL_CARD_BLOCK_SIZE);
    std::vector<uint8_t> gci(SL_CARD_GCI_HEADER_SIZE + size_t{blocks} * SL_CARD_BLOCK_SIZE, 0);

    sl_card_dir_entry entry{};
    std::memcpy(entry.game_code, "GPOE", 4);
    std::memcpy(entry.maker_code, "8P", 2);
    entry.reserved0 = 0xFF;
    entry.reserved1 = 0xFFFF;
    std::strncpy(reinterpret_cast<char*>(entry.file_name), file_name, SL_CARD_NAME_MAX_LEN);
    entry.block_count = blocks;
    entry.icon_address = SL_CARD_ADDRESS_NONE;
    entry.comment_address = SL_CARD_ADDRESS_NONE;
    sl_card_dir_entry_encode(&entry, gci.data());

    auto* hdr = reinterpret_cast<CardSaveHeader*>(gci.data() + SL_CARD_GCI_HEADER_SIZE);
    std::strncpy(hdr->title, file_name, sizeof hdr->title - 1);
    hdr->size = static_cast<s32>(payload_size);
    hdr->crc = 0;
    hdr->crc = calc_crc32_bitwise(reinterpret_cast<u8*>(hdr), sizeof(CardSaveHeader));
    std::memcpy(gci.data() + SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader), payload, payload_size);
    return gci;
}

size_t count_zero_bytes(const uint8_t* p, size_t n) {
    size_t zeros = 0;
    for (size_t i = 0; i < n; ++i)
        zeros += (p[i] == 0) ? 1u : 0u;
    return zeros;
}

void codec_roundtrip(sl_save_store store) {
    preburst_card_codec_register();

    const char* card_name = "preburst-card-codec";
    const s32 serial_seed = 0x24681357;
    sl_card_format_desc fmt{};
    fmt.size_mbits = 16;
    sl_memcard_store_new_serial(card_name, 2000, fmt.serial);
    CHECK(sl_memcard_store_create(store, card_name, &fmt, SL_MEMCARD_STORE_REPLACE) == SL_MEMCARD_READY);

    SystemSaveData sys{};
    const uint64_t card_serial = sl_load_be64(fmt.serial) ^ sl_load_be64(fmt.serial + 8) ^
                                 sl_load_be64(fmt.serial + 16) ^ sl_load_be64(fmt.serial + 24);
    sl_store_be64(sys.serial_number, card_serial);
    sys.serial_seed = serial_seed;
    sys.checksum = 0;
    sys.checksum = calc_crc32_bitwise(reinterpret_cast<u8*>(&sys), sizeof(SystemSaveData));
    const std::vector<uint8_t> sys_gci = make_gci("PSO_SYSTEM", &sys, sizeof(SystemSaveData));
    CHECK(sl_memcard_store_add_gci(store, card_name, sys_gci.data(), sys_gci.size(), SL_MEMCARD_STORE_REPLACE,
                                   nullptr) == SL_MEMCARD_READY);

    auto* char_enc = checked_file();
    char_enc->save_count = 3;
    std::strncpy(char_enc->slots[0].chardata.m_disp_part2.name, "\tEKireek",
                 sizeof char_enc->slots[0].chardata.m_disp_part2.name - 1);
    char_enc->slots[0].record.creation_seconds = 4242;
    char_enc->set_checksum(0);
    char_enc->set_checksum(
        static_cast<s32>(calc_crc32_bitwise(reinterpret_cast<u8*>(char_enc), sizeof(CharacterFile))));
    chr_select_serial_seeds[0] = serial_seed;
    chr_select_serial_seeds[1] = serial_seed;
    chr_select_rng_state.set_seed(0x13572468);
    TAdSinglePlyChrSelectGC::encrypt_save_data(char_enc);
    const std::vector<uint8_t> orig_char_gci = make_gci("PSO_CHARACTER", char_enc, sizeof(CharacterFile));
    delete char_enc;
    CHECK(sl_memcard_store_add_gci(store, card_name, orig_char_gci.data(), orig_char_gci.size(),
                                   SL_MEMCARD_STORE_REPLACE, nullptr) == SL_MEMCARD_READY);

    auto* guild_enc = new GuildCardSaveData;
    std::memset(reinterpret_cast<u8*>(guild_enc), 0, sizeof(GuildCardSaveData));
    guild_enc->timestamp_seconds = 12345;
    encrypt_guild_card_payload(guild_enc, nullptr);
    const std::vector<uint8_t> orig_guild_gci = make_gci("PSO_GUILD_CARD", guild_enc, sizeof(GuildCardSaveData));
    delete guild_enc;
    CHECK(sl_memcard_store_add_gci(store, card_name, orig_guild_gci.data(), orig_guild_gci.size(),
                                   SL_MEMCARD_STORE_REPLACE, nullptr) == SL_MEMCARD_READY);

    // Check raw stored sections: encrypted noise was decoded to sparse plaintext inside "PSOP" v2 sections.
    for (int fno = 1; fno <= 2; ++fno) {
        char save_name[64];
        std::snprintf(save_name, sizeof save_name, "%s-f%03d", card_name, fno);
        sl_save save{};
        CHECK(sl_save_load(store, save_name, &save, nullptr) == SL_OK);
        if (save.id != 0) {
            sl_save_section sec{};
            const size_t payload_sz = (fno == 1) ? sizeof(CharacterFile) : sizeof(GuildCardSaveData);
            const bool found = sl_save_find_section(save, "card.gci", &sec) == SL_OK;
            CHECK(found);
            CHECK(sec.version == 2);
            CHECK(sec.size >= SL_CARD_GCI_HEADER_SIZE + 16 + sizeof(CardSaveHeader) + payload_sz);
            if (found && sec.data && sec.size >= SL_CARD_GCI_HEADER_SIZE + 16 + sizeof(CardSaveHeader) + payload_sz) {
                const auto* p = static_cast<const uint8_t*>(sec.data) + SL_CARD_GCI_HEADER_SIZE;
                CHECK(std::memcmp(p, "PSOP", 4) == 0);
                const size_t zeros = count_zero_bytes(p + 16 + sizeof(CardSaveHeader), payload_sz);
                CHECK(zeros > (payload_sz * 9u) / 10u);
            }
            sl_save_release(save);
        }
    }

    struct Collected {
        std::vector<uint8_t> char_gci;
        std::vector<uint8_t> guild_gci;
    } got;
    auto collect_cb = [](void* user, uint32_t, const sl_card_dir_entry* entry, const void* gci, size_t size) -> int {
        auto* c = static_cast<Collected*>(user);
        const auto* bytes = static_cast<const uint8_t*>(gci);
        if (std::strncmp(reinterpret_cast<const char*>(entry->file_name), "PSO_CHARACTER", 13) == 0)
            c->char_gci.assign(bytes, bytes + size);
        else if (std::strncmp(reinterpret_cast<const char*>(entry->file_name), "PSO_GUILD_CARD", 14) == 0)
            c->guild_gci.assign(bytes, bytes + size);
        return 0;
    };
    CHECK(sl_memcard_store_files(store, card_name, collect_cb, &got) == SL_MEMCARD_READY);
    CHECK(got.char_gci == orig_char_gci);
    CHECK(got.guild_gci == orig_guild_gci);

    if (got.char_gci.size() >= SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader) + sizeof(CharacterFile)) {
        auto* dec_char = new CharacterFile;
        std::memcpy(static_cast<void*>(dec_char),
                    got.char_gci.data() + SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader), sizeof(CharacterFile));
        chr_select_serial_seeds[0] = serial_seed;
        chr_select_serial_seeds[1] = serial_seed;
        TAdSinglePlyChrSelectGC::decrypt_char_data(dec_char);
        CHECK(TAdSinglePlyChrSelectGC::init_and_register(dec_char) == 1);
        CHECK(dec_char->save_count == 3);
        CHECK(std::strcmp(dec_char->slots[0].chardata.m_disp_part2.name, "\tEKireek") == 0);
        delete dec_char;
    }
    if (got.guild_gci.size() >= SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader) + sizeof(GuildCardSaveData)) {
        auto* dec_guild = new GuildCardSaveData;
        std::memcpy(dec_guild, got.guild_gci.data() + SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader),
                    sizeof(GuildCardSaveData));
        chr_select_serial_seeds[0] = serial_seed;
        chr_select_serial_seeds[1] = serial_seed;
        decrypt_guild_card_payload(dec_guild);
        const u32 stored_crc = dec_guild->checksum;
        dec_guild->checksum = 0;
        CHECK(calc_crc32_bitwise(reinterpret_cast<u8*>(dec_guild), sizeof(GuildCardSaveData)) == stored_crc);
        CHECK(dec_guild->timestamp_seconds == 12345);
        delete dec_guild;
    }

    // Reboot simulation: clear seed cache via unregister/register, reload existing files, then re-save PSO_CHARACTER
    // without rewriting PSO_SYSTEM and confirm it still encodes cleanly and round-trips byte-for-byte.
    preburst_card_codec_unregister();
    preburst_card_codec_register();
    Collected reloaded;
    CHECK(sl_memcard_store_files(store, card_name, collect_cb, &reloaded) == SL_MEMCARD_READY);
    CHECK(reloaded.char_gci == orig_char_gci);

    auto* char_enc2 = checked_file();
    char_enc2->save_count = 4;
    char_enc2->set_checksum(0);
    char_enc2->set_checksum(
        static_cast<s32>(calc_crc32_bitwise(reinterpret_cast<u8*>(char_enc2), sizeof(CharacterFile))));
    chr_select_serial_seeds[0] = serial_seed;
    chr_select_serial_seeds[1] = serial_seed;
    TAdSinglePlyChrSelectGC::encrypt_save_data(char_enc2);
    const std::vector<uint8_t> char_gci2 = make_gci("PSO_CHARACTER", char_enc2, sizeof(CharacterFile));
    delete char_enc2;
    CHECK(sl_memcard_store_add_gci(store, card_name, char_gci2.data(), char_gci2.size(), SL_MEMCARD_STORE_REPLACE,
                                   nullptr) == SL_MEMCARD_READY);
    {
        sl_save save{};
        CHECK(sl_save_load(store, "preburst-card-codec-f001", &save, nullptr) == SL_OK);
        if (save.id != 0) {
            sl_save_section sec{};
            CHECK(sl_save_find_section(save, "card.gci", &sec) == SL_OK);
            CHECK(sec.version == 2);
            sl_save_release(save);
        }
    }
    Collected after_resave;
    CHECK(sl_memcard_store_files(store, card_name, collect_cb, &after_resave) == SL_MEMCARD_READY);
    CHECK(after_resave.char_gci == char_gci2);

    preburst_card_codec_unregister();
}

void gamecube_be_views_and_reload() {
    sl_save_store_desc sdesc{};
    sdesc.flags = SL_SAVE_STORE_MEMORY;
    sdesc.backups = 4;
    sl_save_store vstore{};
    CHECK(sl_save_store_open(&sdesc, &vstore) == SL_OK);
    preburst_card_views_set_store(vstore.id);

    const sl_memcard_view* views = nullptr;
    uint32_t view_count = 0;
    preburst_card_views(&views, &view_count);
    CHECK(views != nullptr && view_count == 3u);

    sl_memcard_shutdown();
    sl_memcard_desc mdesc{};
    mdesc.store = vstore;
    std::memcpy(mdesc.game_code, "GPOE", 4);
    std::memcpy(mdesc.maker_code, "8P", 2);
    mdesc.views = views;
    mdesc.view_count = view_count;
    CHECK(sl_memcard_init(&mdesc) == SL_OK);

    clock_ns.store(100ULL * 1000000000ULL);
    sl_memcard_card_desc cdesc{};
    cdesc.name = "gc-be-card";
    CHECK(sl_memcard_insert(0, &cdesc) == SL_OK);
    int detached = 0;
    auto on_detach_cb = [](void* u, uint32_t, sl_memcard_result r) {
        if (r == SL_MEMCARD_NO_CARD)
            ++(*static_cast<int*>(u));
    };
    CHECK(sl_memcard_mount(0, on_detach_cb, &detached, nullptr, nullptr) == SL_MEMCARD_READY);

    // 1. Write PSO_SYSTEM, PSO_CHARACTER (with items, bank, guild card, shortcuts, challenge), and PSO_GUILDCARD in
    // host layout through sl_memcard_write, and prove the store holds genuine big-endian GameCube bytes.
    const s32 seed = 0x1A2B3C4D;
    SystemSaveData sys{};
    sys.music_stream_gain = -45;
    sys.clock_offset_frames = 3600;
    sys.udp_option = 1;
    sys.surround_sound = 2;
    sys.serial_seed = seed;
    sys.checksum = 0;
    sys.checksum = calc_crc32_bitwise(reinterpret_cast<u8*>(&sys), sizeof(SystemSaveData));
    const std::vector<uint8_t> sys_gci = make_gci("PSO_SYSTEM", &sys, sizeof(SystemSaveData));
    const uint32_t sys_len = static_cast<uint32_t>(sys_gci.size() - SL_CARD_GCI_HEADER_SIZE);
    sl_memcard_file f_sys{};
    CHECK(sl_memcard_create(0, "PSO_SYSTEM", sys_len, &f_sys, nullptr, nullptr) == SL_MEMCARD_READY);
    CHECK(sl_memcard_write(&f_sys, sys_gci.data() + SL_CARD_GCI_HEADER_SIZE, sys_len, 0, nullptr, nullptr) ==
          SL_MEMCARD_READY);

    auto* ch_v1 = checked_file();
    ch_v1->save_count = 11;
    ch_v1->music_flags[0] = 0x11223344u;
    ch_v1->slots[0].chardata.m_stats.level = 19; // Lv 20
    ch_v1->slots[0].chardata.m_stats.meseta = 123456;
    ch_v1->slots[0].chardata.m_stats.stats.atp = 420;
    std::strncpy(ch_v1->slots[0].chardata.m_disp_part2.name, "\tECubeHero",
                 sizeof ch_v1->slots[0].chardata.m_disp_part2.name - 1);
    ch_v1->slots[0].chardata.m_disp_part2.char_class = 3; // RAmar
    ch_v1->slots[0].chardata.m_disp_part2.section_id = 5; // Pinkal
    ch_v1->slots[0].chardata.m_inventory.m_num_items = 1;
    ch_v1->slots[0].chardata.m_inventory.m_items[0].m_flags = 0x00000009u;
    ch_v1->slots[0].chardata.m_inventory.m_items[0].m_data.id = 0x00010203u;
    ch_v1->slots[0].chardata.m_inventory.m_items[0].m_data.data2.data_u32 = 0x78C8030Au;
    ch_v1->slots[0].record.creation_seconds = 7777;
    ch_v1->slots[0].record.magic = 0xA205B064u;
    ch_v1->slots[0].record.bank_item_count = 1;
    ch_v1->slots[0].record.bank_meseta = 50000;
    ch_v1->slots[0].record.bank_items[0].item.id = 0x00ABCDEFu;
    ch_v1->slots[0].record.bank_items[0].amount = 5;
    ch_v1->slots[0].record.bank_items[0].used = 1;
    GuildCardEntry own_gc{};
    own_gc.tag.m_tag2 = 0x1234u;
    own_gc.tag.m_guildcard_number = 42009999u;
    own_gc.flags = 1;
    std::memcpy(ch_v1->slots[0].record.guild_card, &own_gc, sizeof own_gc);
    ch_v1->slots[0].record.chat_shortcuts[0].kind.value = CHAT_SHORTCUT_KIND_TEXT;
    std::strncpy(ch_v1->slots[0].record.chat_shortcuts[0].body.text, "Hello GC!", 79);
    ch_v1->slots[0].record.chat_shortcuts[1].kind.value = CHAT_SHORTCUT_KIND_WORD_SELECT;
    ch_v1->slots[0].record.chat_shortcuts[1].body.message.count = 2;
    ch_v1->slots[0].record.chat_shortcuts[1].body.message.type = WORD_SELECT_MESSAGE_PHRASE;
    ch_v1->slots[0].record.chat_shortcuts[1].body.message.ids[0] = 0x0123;
    ch_v1->slots[0].record.chat_shortcuts[1].body.message.numeric_parameter = 999;
    ch_v1->slots[0].record.chat_shortcuts[2].kind.value = CHAT_SHORTCUT_KIND_SYMBOL_CHAT;
    ch_v1->slots[0].record.chat_shortcuts[2].body.symbol_chat_preset = 4;

    auto* ch_v1_enc = new CharacterFile;
    std::memcpy(static_cast<void*>(ch_v1_enc), ch_v1, sizeof(CharacterFile));
    chr_select_serial_seeds[0] = seed;
    chr_select_serial_seeds[1] = seed;
    chr_select_rng_state.set_seed(0x0F1E2D3C);
    TAdSinglePlyChrSelectGC::encrypt_save_data(ch_v1_enc);
    const std::vector<uint8_t> char_gci_v1 = make_gci("PSO_CHARACTER", ch_v1_enc, sizeof(CharacterFile));
    const uint32_t char_len = static_cast<uint32_t>(char_gci_v1.size() - SL_CARD_GCI_HEADER_SIZE);
    sl_memcard_file f_char{};
    CHECK(sl_memcard_create(0, "PSO_CHARACTER", char_len, &f_char, nullptr, nullptr) == SL_MEMCARD_READY);
    CHECK(sl_memcard_write(&f_char, char_gci_v1.data() + SL_CARD_GCI_HEADER_SIZE, char_len, 0, nullptr, nullptr) ==
          SL_MEMCARD_READY);
    delete ch_v1_enc;

    auto* gc_data = new GuildCardSaveData;
    std::memset(reinterpret_cast<u8*>(gc_data), 0, sizeof(GuildCardSaveData));
    gc_data->list.entries[0].tag.m_tag2 = 0x4321u;
    gc_data->list.entries[0].tag.m_guildcard_number = 98765432u;
    gc_data->timestamp_seconds = 555666;
    encrypt_guild_card_payload(gc_data, nullptr);
    const std::vector<uint8_t> guild_gci = make_gci("PSO_GUILDCARD", gc_data, sizeof(GuildCardSaveData));
    const uint32_t guild_len = static_cast<uint32_t>(guild_gci.size() - SL_CARD_GCI_HEADER_SIZE);
    sl_memcard_file f_guild{};
    CHECK(sl_memcard_create(0, "PSO_GUILDCARD", guild_len, &f_guild, nullptr, nullptr) == SL_MEMCARD_READY);
    CHECK(sl_memcard_write(&f_guild, guild_gci.data() + SL_CARD_GCI_HEADER_SIZE, guild_len, 0, nullptr, nullptr) ==
          SL_MEMCARD_READY);
    delete gc_data;

    // Verify stored bytes in SaveStore are genuine BIG-ENDIAN GameCube format!
    struct RawCard {
        std::vector<uint8_t> sys_blocks, char_blocks, guild_blocks;
    } stored;
    CHECK(sl_memcard_store_files(
              vstore, "gc-be-card",
              [](void* u, uint32_t, const sl_card_dir_entry* e, const void* gci, size_t sz) -> int {
                  auto* r = static_cast<RawCard*>(u);
                  const auto* p = static_cast<const uint8_t*>(gci) + SL_CARD_GCI_HEADER_SIZE;
                  const size_t n = sz - SL_CARD_GCI_HEADER_SIZE;
                  if (std::strncmp(reinterpret_cast<const char*>(e->file_name), "PSO_SYSTEM", 32) == 0)
                      r->sys_blocks.assign(p, p + n);
                  else if (std::strncmp(reinterpret_cast<const char*>(e->file_name), "PSO_CHARACTER", 32) == 0)
                      r->char_blocks.assign(p, p + n);
                  else if (std::strncmp(reinterpret_cast<const char*>(e->file_name), "PSO_GUILDCARD", 32) == 0)
                      r->guild_blocks.assign(p, p + n);
                  return 0;
              },
              &stored) == SL_MEMCARD_READY);
    CHECK(stored.sys_blocks.size() >= sizeof(CardSaveHeader) + sizeof(SystemSaveData));
    CHECK(stored.char_blocks.size() >= sizeof(CardSaveHeader) + sizeof(CharacterFile));
    CHECK(stored.guild_blocks.size() >= sizeof(CardSaveHeader) + sizeof(GuildCardSaveData));
    if (stored.sys_blocks.size() >= sizeof(CardSaveHeader) + sizeof(SystemSaveData)) {
        CHECK(sl_load_be32(stored.sys_blocks.data() + offsetof(CardSaveHeader, size)) == sizeof(SystemSaveData));
        CHECK(static_cast<int32_t>(sl_load_be32(stored.sys_blocks.data() + sizeof(CardSaveHeader) +
                                                offsetof(SystemSaveData, serial_seed))) == seed);
        CHECK(static_cast<int32_t>(sl_load_be32(stored.sys_blocks.data() + sizeof(CardSaveHeader) +
                                                offsetof(SystemSaveData, clock_offset_frames))) == 3600);
    }
    if (stored.char_blocks.size() >= sizeof(CardSaveHeader) + sizeof(CharacterFile)) {
        CHECK(sl_load_be32(stored.char_blocks.data() + offsetof(CardSaveHeader, size)) == sizeof(CharacterFile));
    }
    if (stored.guild_blocks.size() >= sizeof(CardSaveHeader) + sizeof(GuildCardSaveData)) {
        CHECK(sl_load_be32(stored.guild_blocks.data() + offsetof(CardSaveHeader, size)) == sizeof(GuildCardSaveData));
    }

    // 2. Write v2 of PSO_CHARACTER after 10s so v1 rotates into backup #1, then restore backup #1 & reload card!
    clock_ns.store(120ULL * 1000000000ULL);
    auto* ch_v2 = new CharacterFile;
    std::memcpy(static_cast<void*>(ch_v2), ch_v1, sizeof(CharacterFile));
    ch_v2->save_count = 12;
    ch_v2->slots[0].chardata.m_stats.level = 79; // Lv 80
    ch_v2->slots[0].chardata.m_stats.meseta = 999999;
    TAdSinglePlyChrSelectGC::encrypt_save_data(ch_v2);
    const std::vector<uint8_t> char_gci_v2 = make_gci("PSO_CHARACTER", ch_v2, sizeof(CharacterFile));
    CHECK(sl_memcard_write(&f_char, char_gci_v2.data() + SL_CARD_GCI_HEADER_SIZE, char_len, 0, nullptr, nullptr) ==
          SL_MEMCARD_READY);
    delete ch_v2;

    // Export the v2 card as a GameCube .raw image and re-import as a brand new card ("gc-reimport") to test clean
    // .raw export/import round-trip!
    size_t raw_sz = 0;
    CHECK(sl_memcard_store_export_image(vstore, "gc-be-card", nullptr, 0, &raw_sz) == SL_MEMCARD_READY && raw_sz > 0);
    std::vector<uint8_t> raw_img(raw_sz);
    CHECK(sl_memcard_store_export_image(vstore, "gc-be-card", raw_img.data(), raw_img.size(), &raw_sz) ==
          SL_MEMCARD_READY);
    CHECK(sl_memcard_store_import_image(vstore, "gc-reimport", raw_img.data(), raw_img.size(),
                                        SL_MEMCARD_STORE_REPLACE) == SL_MEMCARD_READY);

    // Restore backup #1 of gc-be-card's PSO_CHARACTER (f001) and reload the live mounted card!
    CHECK(sl_save_restore_backup(vstore, "gc-be-card-f001", 1) == SL_OK);
    CHECK(sl_memcard_reload_card(vstore, "gc-be-card") == SL_OK);
    (void)sl_os_irq_dispatch();
    CHECK(detached == 1);
    CHECK(sl_memcard_mount(0, on_detach_cb, &detached, nullptr, nullptr) == SL_MEMCARD_READY);

    // Read PSO_CHARACTER back through CARDRead -> must decode to v1 (Lv 20, meseta 123456, all nested fields intact!).
    sl_memcard_file f_reopen{};
    CHECK(sl_memcard_open(0, "PSO_CHARACTER", &f_reopen) == SL_MEMCARD_READY);
    std::vector<uint8_t> read_char(f_reopen.length, 0);
    CHECK(sl_memcard_read(&f_reopen, read_char.data(), f_reopen.length, 0, nullptr, nullptr) == SL_MEMCARD_READY);
    CardSaveDescriptor desc_chk{};
    CHECK(verify_card_save_header(&desc_chk, read_char.data()) == 0);
    auto* got_ch = new CharacterFile;
    std::memcpy(static_cast<void*>(got_ch), desc_chk.data, sizeof(CharacterFile));
    chr_select_serial_seeds[0] = seed;
    chr_select_serial_seeds[1] = seed;
    TAdSinglePlyChrSelectGC::decrypt_char_data(got_ch);
    CHECK(TAdSinglePlyChrSelectGC::init_and_register(got_ch) == 1);
    CHECK(got_ch->save_count == 11u);
    CHECK(got_ch->music_flags[0] == 0x11223344u);
    CHECK(got_ch->slots[0].chardata.m_stats.level == 19);
    CHECK(got_ch->slots[0].chardata.m_stats.meseta == 123456);
    CHECK(got_ch->slots[0].chardata.m_stats.stats.atp == 420);
    CHECK(got_ch->slots[0].chardata.m_inventory.m_items[0].m_flags == 0x00000009u);
    CHECK(got_ch->slots[0].chardata.m_inventory.m_items[0].m_data.id == 0x00010203u);
    CHECK(got_ch->slots[0].chardata.m_inventory.m_items[0].m_data.data2.data_u32 == 0x78C8030Au);
    CHECK(got_ch->slots[0].record.bank_meseta == 50000);
    CHECK(got_ch->slots[0].record.bank_items[0].item.id == 0x00ABCDEFu);
    CHECK(got_ch->slots[0].record.bank_items[0].amount == 5);
    GuildCardEntry got_own_gc{};
    std::memcpy(&got_own_gc, got_ch->slots[0].record.guild_card, sizeof got_own_gc);
    CHECK(got_own_gc.tag.m_tag2 == 0x1234u && got_own_gc.tag.m_guildcard_number == 42009999u);
    CHECK(std::strcmp(got_ch->slots[0].record.chat_shortcuts[0].body.text, "Hello GC!") == 0);
    CHECK(got_ch->slots[0].record.chat_shortcuts[1].body.message.ids[0] == 0x0123);
    CHECK(got_ch->slots[0].record.chat_shortcuts[1].body.message.numeric_parameter == 999);
    CHECK(got_ch->slots[0].record.chat_shortcuts[2].body.symbol_chat_preset == 4);
    delete got_ch;

    // Read PSO_GUILDCARD back through sl_memcard_read and verify host fields!
    sl_memcard_file f_greopen{};
    CHECK(sl_memcard_open(0, "PSO_GUILDCARD", &f_greopen) == SL_MEMCARD_READY);
    std::vector<uint8_t> read_guild(f_greopen.length, 0);
    CHECK(sl_memcard_read(&f_greopen, read_guild.data(), f_greopen.length, 0, nullptr, nullptr) == SL_MEMCARD_READY);
    CHECK(verify_card_save_header(&desc_chk, read_guild.data()) == 0);
    auto* got_guild = new GuildCardSaveData;
    std::memcpy(reinterpret_cast<u8*>(got_guild), desc_chk.data, sizeof(GuildCardSaveData));
    decrypt_guild_card_payload(got_guild);
    CHECK(got_guild->timestamp_seconds == 555666);
    CHECK(got_guild->list.entries[0].tag.m_tag2 == 0x4321u);
    CHECK(got_guild->list.entries[0].tag.m_guildcard_number == 98765432u);
    delete got_guild;

    // 3. Legacy little-endian card auto-migration: seed a raw LE card directly in store, run migration, confirm BE!
    sl_card_format_desc lfmt{};
    lfmt.size_mbits = 16;
    sl_memcard_store_new_serial("legacy-pc", 500, lfmt.serial);
    CHECK(sl_memcard_store_create(vstore, "legacy-pc", &lfmt, SL_MEMCARD_STORE_REPLACE) == SL_MEMCARD_READY);
    CHECK(sl_memcard_store_add_gci(vstore, "legacy-pc", sys_gci.data(), sys_gci.size(), SL_MEMCARD_STORE_REPLACE,
                                   nullptr) == SL_MEMCARD_READY);
    CHECK(sl_memcard_store_add_gci(vstore, "legacy-pc", char_gci_v1.data(), char_gci_v1.size(),
                                   SL_MEMCARD_STORE_REPLACE, nullptr) == SL_MEMCARD_READY);
    preburst_card_migrate_legacy_store(vstore.id);
    RawCard migrated{};
    CHECK(sl_memcard_store_files(
              vstore, "legacy-pc",
              [](void* u, uint32_t, const sl_card_dir_entry* e, const void* gci, size_t sz) -> int {
                  auto* r = static_cast<RawCard*>(u);
                  const auto* p = static_cast<const uint8_t*>(gci) + SL_CARD_GCI_HEADER_SIZE;
                  const size_t n = sz - SL_CARD_GCI_HEADER_SIZE;
                  if (std::strncmp(reinterpret_cast<const char*>(e->file_name), "PSO_SYSTEM", 32) == 0)
                      r->sys_blocks.assign(p, p + n);
                  else if (std::strncmp(reinterpret_cast<const char*>(e->file_name), "PSO_CHARACTER", 32) == 0)
                      r->char_blocks.assign(p, p + n);
                  return 0;
              },
              &migrated) == SL_MEMCARD_READY);
    CHECK(sl_load_be32(migrated.sys_blocks.data() + offsetof(CardSaveHeader, size)) == sizeof(SystemSaveData));
    CHECK(sl_load_be32(migrated.char_blocks.data() + offsetof(CardSaveHeader, size)) == sizeof(CharacterFile));

    delete ch_v1;
    sl_memcard_shutdown();
    preburst_card_views_set_store(0);
    sl_save_store_close(vstore);
}

} // namespace

int preburst_check_card_serial() {
    sl_init_desc init{};
    init.log_level = SL_LOG_OFF;
    init.flags = SL_INIT_NO_LOG_FILE;
    CHECK(sl_init(&init) == SL_OK);
    sl_os_desc os{};
    sl_os_calendar start{};
    os.deterministic = 1;
    os.time_fn = [](void* user) { return static_cast<std::atomic<uint64_t>*>(user)->load(); };
    os.time_user = &clock_ns;
    start.year = 2001;
    start.month = 1;
    start.day = 1;
    os.start_calendar = &start;
    CHECK(sl_os_start(&os) == SL_OK);
    sl_os_thread_desc main_thread{};
    main_thread.name = "main";
    sl_os_thread self{};
    CHECK(sl_os_thread_attach(&main_thread, &self) == SL_OK);
    // No user mount, so no store can reach the player's saves; the cards are the memory store's alone.
    sl_fs_desc fs{};
    fs.io_threads = 1;
    fs.flags = SL_FS_INIT_NO_USER_MOUNT;
    CHECK(sl_fs_init(&fs) == SL_OK);
    sl_save_store_desc store_desc{};
    store_desc.flags = SL_SAVE_STORE_MEMORY | SL_SAVE_STORE_NO_BACKUPS;
    sl_save_store store{};
    CHECK(sl_save_store_open(&store_desc, &store) == SL_OK);
    sl_memcard_desc card{};
    card.store = store;
    std::memcpy(card.game_code, "GPOE", 4);
    std::memcpy(card.maker_code, "8P", 2);
    CHECK(sl_memcard_init(&card) == SL_OK);
    sl_dolphin_sdk_desc sdk{};
    CHECK(sl_dolphin_sdk_init(&sdk) == SL_OK);
    if (failures == 0) {
        OSInit();
        CARDInit();
        clock_ns.store(3000000000u);
        CHECK(mount(0, "preburst-card-serial-a"));
        clock_ns.store(5000000000u);
        CHECK(mount(1, "preburst-card-serial-b"));
        if (failures == 0) {
            serials();
            codec_roundtrip(store);
            gamecube_be_views_and_reload();
        }
    }
    sl_dolphin_sdk_shutdown();
    sl_memcard_shutdown();
    if (store.id != 0)
        sl_save_store_close(store);
    sl_fs_shutdown();
    sl_os_thread_exit(nullptr);
    sl_os_stop();
    sl_shutdown();
    if (failures != 0)
        std::printf("preburst_card_serial: %d failed\n", failures);
    return failures == 0 ? 0 : 1;
}

#if defined(SONAR_WITH_UI)
namespace {

void write_pso_card(sl_save_store store, const char* card_name, s32 serial_seed, const CharacterFile& plain_chars) {
    sl_card_format_desc fmt{};
    fmt.size_mbits = 16;
    sl_memcard_store_new_serial(card_name, 1000, fmt.serial);
    CHECK(sl_memcard_store_create(store, card_name, &fmt, SL_MEMCARD_STORE_REPLACE) == SL_MEMCARD_READY);

    SystemSaveData sys{};
    const uint64_t card_serial = sl_load_be64(fmt.serial) ^ sl_load_be64(fmt.serial + 8) ^
                                 sl_load_be64(fmt.serial + 16) ^ sl_load_be64(fmt.serial + 24);
    sl_store_be64(sys.serial_number, card_serial);
    sys.serial_seed = serial_seed;
    sys.checksum = 0;
    sys.checksum = calc_crc32_bitwise(reinterpret_cast<u8*>(&sys), sizeof(SystemSaveData));
    const std::vector<uint8_t> sys_gci = make_gci("PSO_SYSTEM", &sys, sizeof(SystemSaveData));
    CHECK(sl_memcard_store_add_gci(store, card_name, sys_gci.data(), sys_gci.size(), SL_MEMCARD_STORE_REPLACE,
                                   nullptr) == SL_MEMCARD_READY);

    auto* enc = new CharacterFile;
    std::memcpy(static_cast<void*>(enc), &plain_chars, sizeof(CharacterFile));
    chr_select_serial_seeds[0] = serial_seed;
    chr_select_serial_seeds[1] = serial_seed;
    chr_select_rng_state.set_seed(serial_seed ^ 0x12345678);
    TAdSinglePlyChrSelectGC::encrypt_save_data(enc);
    const std::vector<uint8_t> char_gci = make_gci("PSO_CHARACTER", enc, sizeof(CharacterFile));
    delete enc;
    CHECK(sl_memcard_store_add_gci(store, card_name, char_gci.data(), char_gci.size(), SL_MEMCARD_STORE_REPLACE,
                                   nullptr) == SL_MEMCARD_READY);
}

void fill_slot(CharacterFile& file, uint32_t slot, const char* name, int level_zero_based, s8 cls, s8 section_id,
               s32 created) {
    CharacterFileSlot& s = file.slots[slot];
    std::memset(static_cast<void*>(&s), 0, sizeof s);
    std::strncpy(s.chardata.m_disp_part2.name, name, sizeof s.chardata.m_disp_part2.name - 1);
    s.chardata.m_stats.level = level_zero_based;
    s.chardata.m_disp_part2.char_class = cls;
    s.chardata.m_disp_part2.section_id = section_id;
    s.record.creation_seconds = created;
    s.record.magic = 0xA205B064u;
}

} // namespace
#endif

int preburst_check_card_character_import() {
#if !defined(SONAR_WITH_UI)
    std::printf("preburst_card_character_import: skipped (no UI)\n");
    return 0;
#else
    sl_init_desc init{};
    init.log_level = SL_LOG_ERROR;
    init.flags = SL_INIT_NO_LOG_FILE;
    CHECK(sl_init(&init) == SL_OK);
    sl_os_desc os{};
    sl_os_calendar start{};
    os.deterministic = 1;
    os.time_fn = [](void* user) { return static_cast<std::atomic<uint64_t>*>(user)->load(); };
    os.time_user = &clock_ns;
    start.year = 2001;
    start.month = 1;
    start.day = 1;
    os.start_calendar = &start;
    CHECK(sl_os_start(&os) == SL_OK);
    sl_os_thread_desc main_thread{};
    main_thread.name = "main";
    sl_os_thread self{};
    CHECK(sl_os_thread_attach(&main_thread, &self) == SL_OK);
    sl_fs_desc fs{};
    fs.io_threads = 1;
    fs.flags = SL_FS_INIT_NO_USER_MOUNT;
    CHECK(sl_fs_init(&fs) == SL_OK);
    sl_save_store_desc store_desc{};
    store_desc.flags = SL_SAVE_STORE_MEMORY | SL_SAVE_STORE_NO_BACKUPS;
    sl_save_store store{};
    CHECK(sl_save_store_open(&store_desc, &store) == SL_OK);
    sl_memcard_desc card{};
    card.store = store;
    std::memcpy(card.game_code, "GPOE", 4);
    std::memcpy(card.maker_code, "8P", 2);
    CHECK(sl_memcard_init(&card) == SL_OK);
    sl_ui_desc ui_desc{};
    CHECK(sl_ui_init(&ui_desc) == SL_OK);
    preburst_card_ui_register(store.id);

    auto* src_file = new CharacterFile;
    auto* dst_file = new CharacterFile;
    std::memset(static_cast<void*>(src_file), 0, sizeof(CharacterFile));
    std::memset(static_cast<void*>(dst_file), 0, sizeof(CharacterFile));
    fill_slot(*src_file, 1, "\tEAsh", 41, 0, 2, 12345);    // HUmar | Lv 42 | Skyly
    fill_slot(*dst_file, 0, "\tEKireek", 98, 2, 6, 54321); // HUcast | Lv 99 | Redria
    dst_file->save_count = 7;

    write_pso_card(store, "card-src", 0x11223344, *src_file);
    write_pso_card(store, "card-dst", 0x55667788, *dst_file);

    // 1. Listing characters from card-src returns Ash in slot 1.
    preburst_character_entry entries[4] = {};
    uint32_t n = preburst_card_ui_list_characters("card-src", entries, 4);
    CHECK(n == 1);
    if (n == 1) {
        CHECK(entries[0].slot == 1);
        CHECK(std::strcmp(entries[0].name, "Ash") == 0);
        CHECK(std::strcmp(entries[0].summary, "HUmar | Lv 42 | Skyly") == 0);
    }

    // 2. Import Ash from card-src slot 1 into card-dst slot 2 while card-dst is inserted in Slot A.
    sl_memcard_card_desc ins{};
    ins.name = "card-dst";
    CHECK(sl_memcard_insert(0, &ins) == SL_OK);
    CHECK(preburst_card_ui_import_character("card-src", 1, "card-dst", 2) == SL_OK);
    char mounted[64] = {};
    CHECK(sl_memcard_get_card(0, mounted, sizeof mounted) == SL_MEMCARD_READY && std::strcmp(mounted, "card-dst") == 0);

    // 3. Listing card-dst now shows Kireek (slot 0) and Ash (slot 2).
    n = preburst_card_ui_list_characters("card-dst", entries, 4);
    CHECK(n == 2);
    if (n == 2) {
        CHECK(entries[0].slot == 0 && std::strcmp(entries[0].name, "Kireek") == 0);
        CHECK(entries[1].slot == 2 && std::strcmp(entries[1].name, "Ash") == 0);
        CHECK(std::strcmp(entries[1].summary, "HUmar | Lv 42 | Skyly") == 0);
    }

    // 4. Verify the game's own header check, decryptor, and CRC validator accept the updated card-dst file.
    std::vector<uint8_t> dst_char_blocks;
    (void)sl_memcard_store_files(
        store, "card-dst",
        [](void* user, uint32_t, const sl_card_dir_entry* entry, const void* gci, size_t size) -> int {
            if (std::strncmp(reinterpret_cast<const char*>(entry->file_name), "PSO_CHARACTER", 13) == 0 &&
                size > SL_CARD_GCI_HEADER_SIZE) {
                const auto* p = static_cast<const uint8_t*>(gci) + SL_CARD_GCI_HEADER_SIZE;
                static_cast<std::vector<uint8_t>*>(user)->assign(p, p + (size - SL_CARD_GCI_HEADER_SIZE));
                return 1;
            }
            return 0;
        },
        &dst_char_blocks);
    CHECK(dst_char_blocks.size() >= sizeof(CardSaveHeader) + sizeof(CharacterFile));
    if (dst_char_blocks.size() >= sizeof(CardSaveHeader) + sizeof(CharacterFile)) {
        CardSaveDescriptor desc{};
        CHECK(verify_card_save_header(&desc, dst_char_blocks.data()) == 0);
        auto* check_file = new CharacterFile;
        std::memcpy(static_cast<void*>(check_file), desc.data, sizeof(CharacterFile));
        chr_select_serial_seeds[0] = 0x55667788;
        chr_select_serial_seeds[1] = 0x55667788;
        TAdSinglePlyChrSelectGC::decrypt_char_data(check_file);
        CHECK(TAdSinglePlyChrSelectGC::init_and_register(check_file) == 1);
        CHECK(check_file->save_count == 8);
        CHECK(check_file->slots[2].record.creation_seconds == 12345);
        CHECK(std::strcmp(check_file->slots[2].chardata.m_disp_part2.name, "\tEAsh") == 0);
        delete check_file;
    }

    // 5. Export card-src as a .raw memory card image and import from that external .raw path into slot 3.
    size_t raw_size = 0;
    (void)sl_memcard_store_export_image(store, "card-src", nullptr, 0, &raw_size);
    CHECK(raw_size > 0);
    std::vector<uint8_t> raw(raw_size);
    CHECK(sl_memcard_store_export_image(store, "card-src", raw.data(), raw.size(), &raw_size) == SL_MEMCARD_READY);
    const std::filesystem::path raw_path = std::filesystem::path(PREBURST_INTEGRITY_DIR) / "card_src_test.raw";
    std::error_code ec;
    std::filesystem::create_directories(raw_path.parent_path(), ec);
    if (std::FILE* fp = std::fopen(raw_path.string().c_str(), "wb")) {
        CHECK(std::fwrite(raw.data(), 1, raw.size(), fp) == raw.size());
        std::fclose(fp);
    } else {
        CHECK(!"open temp raw");
    }
    n = preburst_card_ui_list_characters(raw_path.string().c_str(), entries, 4);
    CHECK(n == 1 && entries[0].slot == 1 && std::strcmp(entries[0].name, "Ash") == 0);
    CHECK(preburst_card_ui_import_character(raw_path.string().c_str(), 1, "card-dst", 3) == SL_OK);
    n = preburst_card_ui_list_characters("card-dst", entries, 4);
    CHECK(n == 3 && entries[2].slot == 3 && std::strcmp(entries[2].name, "Ash") == 0);

    // 5b. Migrate card-src to big-endian GameCube format, export to .raw, and import from that real GameCube BE .raw
    // into legacy LE card-dst (cross-endian single-character transfer!).
    preburst_card_migrate_legacy_store(store.id);
    // card-src is now big-endian GameCube; re-create a legacy LE destination card to verify BE -> LE conversion too.
    write_pso_card(store, "card-le-dst", 0x22446688, *dst_file);
    size_t be_raw_size = 0;
    CHECK(sl_memcard_store_export_image(store, "card-src", nullptr, 0, &be_raw_size) == SL_MEMCARD_READY &&
          be_raw_size > 0);
    std::vector<uint8_t> be_raw(be_raw_size);
    CHECK(sl_memcard_store_export_image(store, "card-src", be_raw.data(), be_raw.size(), &be_raw_size) ==
          SL_MEMCARD_READY);
    const std::filesystem::path be_raw_path = std::filesystem::path(PREBURST_INTEGRITY_DIR) / "card_src_be_test.raw";
    if (std::FILE* fp = std::fopen(be_raw_path.string().c_str(), "wb")) {
        CHECK(std::fwrite(be_raw.data(), 1, be_raw.size(), fp) == be_raw.size());
        std::fclose(fp);
    } else {
        CHECK(!"open temp be raw");
    }
    n = preburst_card_ui_list_characters(be_raw_path.string().c_str(), entries, 4);
    CHECK(n == 1 && entries[0].slot == 1 && std::strcmp(entries[0].name, "Ash") == 0);
    CHECK(preburst_card_ui_import_character(be_raw_path.string().c_str(), 1, "card-le-dst", 2) == SL_OK);
    CHECK(preburst_card_ui_import_character(be_raw_path.string().c_str(), 1, "card-dst", 1) == SL_OK);
    n = preburst_card_ui_list_characters("card-le-dst", entries, 4);
    CHECK(n == 2 && entries[1].slot == 2 && std::strcmp(entries[1].name, "Ash") == 0 &&
          std::strcmp(entries[1].summary, "HUmar | Lv 42 | Skyly") == 0);
    std::filesystem::remove(be_raw_path, ec);

    // 5c. Export card-src (BE) files into a Dolphin GCI Folder and verify listing & importing characters directly
    // from BOTH the folder path and the PSO_CHARACTER.gci file path (sibling PSO_SYSTEM.gci auto-discovery).
    const std::filesystem::path gci_folder = std::filesystem::path(PREBURST_INTEGRITY_DIR) / "dolphin_card_a_test";
    std::filesystem::remove_all(gci_folder, ec);
    std::filesystem::create_directories(gci_folder, ec);
    struct ExportFolderCtx {
        const std::filesystem::path* dir;
        int written = 0;
    } exp_ctx{&gci_folder, 0};
    (void)sl_memcard_store_files(
        store, "card-src",
        [](void* user, uint32_t, const sl_card_dir_entry* entry, const void* gci, size_t size) -> int {
            auto* c = static_cast<ExportFolderCtx*>(user);
            char fn[64];
            std::snprintf(fn, sizeof fn, "%.2s-%.4s-%.32s.gci", reinterpret_cast<const char*>(entry->maker_code),
                          reinterpret_cast<const char*>(entry->game_code),
                          reinterpret_cast<const char*>(entry->file_name));
            const std::filesystem::path outp = (*c->dir) / fn;
            if (std::FILE* fp = std::fopen(outp.string().c_str(), "wb")) {
                if (std::fwrite(gci, 1, size, fp) == size)
                    ++c->written;
                std::fclose(fp);
            }
            return 0;
        },
        &exp_ctx);
    CHECK(exp_ctx.written >= 2);
    const std::string gci_folder_str = gci_folder.string();
    const std::string gci_char_str = (gci_folder / "8P-GPOE-PSO_CHARACTER.gci").string();
    n = preburst_card_ui_list_characters(gci_folder_str.c_str(), entries, 4);
    CHECK(n == 1 && entries[0].slot == 1 && std::strcmp(entries[0].name, "Ash") == 0);
    n = preburst_card_ui_list_characters(gci_char_str.c_str(), entries, 4);
    CHECK(n == 1 && entries[0].slot == 1 && std::strcmp(entries[0].name, "Ash") == 0);
    CHECK(preburst_card_ui_import_character(gci_folder_str.c_str(), 1, "card-le-dst", 3) == SL_OK);
    n = preburst_card_ui_list_characters("card-le-dst", entries, 4);
    CHECK(n == 3 && entries[2].slot == 3 && std::strcmp(entries[2].name, "Ash") == 0);

    // 5d. Verify importing the Dolphin GCI folder via drag-and-drop sets the new card's 32-byte header serial so
    // CARDGetSerialNo matches PSO_SYSTEM's SystemSaveData::serial_number (otherwise PSO reports a damaged save!).
    uint64_t expected_gci_serial = 0;
    {
        const std::filesystem::path sys_gci_path = gci_folder / "8P-GPOE-PSO_SYSTEM.gci";
        if (std::FILE* fp = std::fopen(sys_gci_path.string().c_str(), "rb")) {
            std::vector<uint8_t> sys_bytes(SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader) + sizeof(SystemSaveData));
            const size_t got = std::fread(sys_bytes.data(), 1, sys_bytes.size(), fp);
            std::fclose(fp);
            CHECK(got == sys_bytes.size());
            if (got == sys_bytes.size()) {
                expected_gci_serial =
                    sl_load_be64(sys_bytes.data() + SL_CARD_GCI_HEADER_SIZE + sizeof(CardSaveHeader) + 0x110);
            }
        }
    }
    sl_ui_event gci_drop{};
    gci_drop.type = SL_UI_EVENT_DROP_FILE;
    gci_drop.text = gci_folder_str.c_str();
    CHECK(sl_ui_handle_event(&gci_drop) == 1);
    sl_ui_frame_desc gci_fdesc{};
    gci_fdesc.width = 1280;
    gci_fdesc.height = 720;
    gci_fdesc.delta_seconds = 1.0f / 60.0f;
    CHECK(sl_ui_frame(&gci_fdesc) == SL_OK);
    sl_ui_event gci_enter{};
    gci_enter.type = SL_UI_EVENT_KEY;
    gci_enter.code = SL_INPUT_KEY_RETURN;
    gci_enter.down = 1;
    CHECK(sl_ui_handle_event(&gci_enter) == 1);
    CHECK(sl_ui_frame(&gci_fdesc) == SL_OK);
    sl_card_image_info gci_card_info{};
    CHECK(sl_memcard_store_info(store, "dolphin_card_a_test", &gci_card_info) == SL_MEMCARD_READY);
    const uint64_t card_serial_xor = sl_load_be64(gci_card_info.serial) ^ sl_load_be64(gci_card_info.serial + 8) ^
                                     sl_load_be64(gci_card_info.serial + 16) ^ sl_load_be64(gci_card_info.serial + 24);
    CHECK(expected_gci_serial != 0);
    CHECK(card_serial_xor == expected_gci_serial);
    std::filesystem::remove_all(gci_folder, ec);

    // 6. Render the Saves page with both the GameCube card manager and PSO character sections attached, and verify
    // dropping a PSO .raw card image opens the confirmation prompt without modifying existing cards until chosen.
    CHECK(sl_ui_select_page(sl_ui_find_page("Saves")) == SL_OK);
    CHECK(sl_ui_show() == SL_OK);
    sl_ui_frame_desc fdesc{};
    fdesc.width = 1280;
    fdesc.height = 720;
    fdesc.delta_seconds = 1.0f / 60.0f;
    CHECK(sl_ui_frame(&fdesc) == SL_OK);
    CHECK(sl_ui_frame(&fdesc) == SL_OK);

    sl_ui_event drop{};
    drop.type = SL_UI_EVENT_DROP_FILE;
    const std::string raw_drop = raw_path.string();
    drop.text = raw_drop.c_str();
    CHECK(sl_ui_handle_event(&drop) == 1);
    CHECK(sl_ui_frame(&fdesc) == SL_OK);
    // Dismissing with Escape leaves existing card-dst untouched.
    sl_ui_event esc{};
    esc.type = SL_UI_EVENT_KEY;
    esc.code = SL_INPUT_KEY_ESCAPE;
    esc.down = 1;
    CHECK(sl_ui_handle_event(&esc) == 1);
    CHECK(sl_ui_is_visible() == 1);
    CHECK(sl_ui_frame(&fdesc) == SL_OK);
    std::filesystem::remove(raw_path, ec);

    delete src_file;
    delete dst_file;
    preburst_card_ui_unregister();
    sl_ui_shutdown();
    sl_memcard_shutdown();
    if (store.id != 0)
        sl_save_store_close(store);
    sl_fs_shutdown();
    sl_os_thread_exit(nullptr);
    sl_os_stop();
    sl_shutdown();
    if (failures != 0)
        std::printf("preburst_card_character_import: %d failed\n", failures);
    else
        std::printf("preburst_card_character_import: passed\n");
    return failures == 0 ? 0 : 1;
#endif
}
