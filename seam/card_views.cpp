// SPDX-License-Identifier: GPL-3.0-or-later
// GameCube big-endian <-> host memory card views (sl_memcard_view) for Phantasy Star Online Episode I & II Plus
// (PSO_SYSTEM, PSO_CHARACTER, PSO_GUILDCARD), generated from seam/pso_saves.schema and verified against DWARF.
//
// Console cards and exported .raw / .gci files always keep genuine big-endian GameCube bytes so saves interoperate
// directly with Dolphin and real GameCube hardware. to_host transparently accepts both genuine big-endian GameCube
// saves and legacy little-endian pre:burst PC saves (from builds before card views), and preburst_card_migrate_legacy
// upgrades existing PC cards on disk to genuine big-endian GameCube format (retaining the prior copy as backup #1).
#include "preburst_seam.h"
#include "preburst_seam_internal.h"

#include "pso/player/GuildCardSaveData.h"
#include "pso/system/ControllerInput.h"
#include "pso/system/save/CharacterFile.h"
#include "pso/ui/frontend/TAdPlayerLoadGC_MemCard.h"
#include "pso/ui/frontend/TAdSinglePlyChrSelectGC.h"
#if defined(PREBURST_HAS_SAVES_SCHEMA)
#include "pso_saves.schema.h"
#endif

#include <sonar/endian.h>
#include <sonar/fmt/card/card.h>
#include <sonar/kit/card/card.h>
#include <sonar/kit/card/store.h>
#include <sonar/log.h>
#include <sonar/save.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace {

constexpr size_t pso_hdr_size = sizeof(CardSaveHeader);      // 0x2048
constexpr size_t pso_sys_size = sizeof(SystemSaveData);      // 0x11C
constexpr size_t pso_char_size = sizeof(CharacterFile);      // 0x1156C
constexpr size_t pso_guild_size = sizeof(GuildCardSaveData); // 0xE28C
constexpr size_t pso_hdr_size_off = offsetof(CardSaveHeader, size);
constexpr size_t pso_hdr_crc_off = offsetof(CardSaveHeader, crc);
constexpr size_t pso_sys_seed_off = offsetof(SystemSaveData, serial_seed);
constexpr size_t pso_char_seed_off = offsetof(CharacterFile, cipher_seed);
constexpr size_t pso_guild_seed_off = pso_guild_size - sizeof(uint32_t);

static_assert(pso_hdr_size == 0x2048, "CardSaveHeader size");
static_assert(pso_sys_size == 0x11C, "SystemSaveData size");
static_assert(pso_char_size == 0x1156C, "CharacterFile size");
static_assert(pso_guild_size == 0xE28C, "GuildCardSaveData size");

uint32_t crc32_bitwise(const uint8_t* data, size_t size) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int j = 0; j < 8; ++j)
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i)
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

// PSO's 55-word lagged subtractive RNG matching decomp:src/pso/system/SubtractiveRng.cpp and the BE32 overrides.
struct PsoSaveRng {
    int32_t pos = 55;
    uint32_t table[56] = {};
    uint8_t shuf[256] = {};
    uint8_t unshuf[256] = {};

    void refill() {
        for (int i = 1; i < 25; ++i)
            table[i] -= table[i + 31];
        for (int i = 25; i < 56; ++i)
            table[i] -= table[i - 24];
    }

    void set_seed(int32_t s) {
        uint32_t seed = static_cast<uint32_t>(s);
        table[55] = seed;
        uint32_t prev = 1;
        for (int i = 1; i < 55; ++i) {
            const int idx = (21 * i) % 55;
            table[idx] = prev;
            prev = seed - prev;
            seed = table[idx];
        }
        for (int k = 0; k < 4; ++k)
            refill();
        pos = 55;
    }

    uint32_t next() {
        if (++pos > 55) {
            refill();
            pos = 1;
        }
        return table[pos];
    }

    uint16_t range(uint16_t x) { return static_cast<uint16_t>((uint32_t{x} * (next() >> 16)) >> 16); }

    void make_shuffle() {
        for (int i = 0; i < 256; ++i)
            shuf[i] = static_cast<uint8_t>(i);
        for (int i = 255; i >= 0; --i) {
            const uint16_t idx = range(static_cast<uint16_t>(i + 1));
            const uint8_t val = shuf[idx];
            shuf[idx] = shuf[i];
            unshuf[val] = static_cast<uint8_t>(i);
            shuf[i] = val;
        }
    }

    void unshuffle(const uint8_t* src, uint8_t* dst, size_t size) const {
        std::memcpy(dst, src, size);
        for (size_t blk = 0; blk < (size >> 8); ++blk)
            for (size_t i = 0; i < 256; ++i)
                dst[(blk << 8) + unshuf[i]] = src[(blk << 8) + i];
    }

    void permute(const uint8_t* src, uint8_t* dst, size_t size) const {
        std::memcpy(dst, src, size);
        for (size_t blk = 0; blk < (size >> 8); ++blk)
            for (size_t i = 0; i < 256; ++i)
                dst[(blk << 8) + shuf[i]] = src[(blk << 8) + i];
    }

    void apply_sub_be(uint8_t* buf, size_t len) {
        const size_t n = (len + 3) / 4;
        for (size_t i = 0; i < n; ++i)
            sl_store_be32(buf + i * 4, next() - sl_load_be32(buf + i * 4));
    }

    void xor_be(uint8_t* buf, size_t len) {
        const size_t n = (len + 3) / 4;
        for (size_t i = 0; i < n; ++i)
            sl_store_be32(buf + i * 4, sl_load_be32(buf + i * 4) ^ next());
    }
};

constexpr size_t seed_ring_cap = 16;
std::mutex g_view_mutex;
int32_t g_seed_ring[seed_ring_cap] = {};
size_t g_seed_count = 0;
sl_save_store g_view_store{0};

void remember_seed(int32_t seed) {
    const std::lock_guard<std::mutex> lock(g_view_mutex);
    for (size_t i = 0; i < g_seed_count; ++i) {
        if (g_seed_ring[i] == seed) {
            for (size_t j = i; j > 0; --j)
                g_seed_ring[j] = g_seed_ring[j - 1];
            g_seed_ring[0] = seed;
            return;
        }
    }
    const size_t limit = g_seed_count < seed_ring_cap ? g_seed_count : seed_ring_cap - 1;
    for (size_t j = limit; j > 0; --j)
        g_seed_ring[j] = g_seed_ring[j - 1];
    g_seed_ring[0] = seed;
    if (g_seed_count < seed_ring_cap)
        ++g_seed_count;
}

size_t snapshot_seeds(int32_t (&out)[seed_ring_cap]) {
    const std::lock_guard<std::mutex> lock(g_view_mutex);
    for (size_t i = 0; i < g_seed_count; ++i)
        out[i] = g_seed_ring[i];
    return g_seed_count;
}

uint32_t load_u32(const uint8_t* p, bool be) { return be ? sl_load_be32(p) : sl_load_le32(p); }
void store_u32(uint8_t* p, uint32_t v, bool be) {
    if (be)
        sl_store_be32(p, v);
    else
        sl_store_le32(p, v);
}

enum class HeaderKind { invalid, big_endian, little_endian };

HeaderKind inspect_header(const uint8_t* blocks, size_t length, uint32_t expected_payload_size) {
    if (length < pso_hdr_size + expected_payload_size)
        return HeaderKind::invalid;
    std::vector<uint8_t> hdr(blocks, blocks + pso_hdr_size);
    const uint32_t crc_be = sl_load_be32(hdr.data() + pso_hdr_crc_off);
    const uint32_t crc_le = sl_load_le32(hdr.data() + pso_hdr_crc_off);
    const uint32_t sz_be = sl_load_be32(hdr.data() + pso_hdr_size_off);
    const uint32_t sz_le = sl_load_le32(hdr.data() + pso_hdr_size_off);
    std::memset(hdr.data() + pso_hdr_crc_off, 0, 4);
    const uint32_t actual = crc32_bitwise(hdr.data(), pso_hdr_size);
    if (actual == crc_be && sz_be == expected_payload_size)
        return HeaderKind::big_endian;
    if (actual == crc_le && sz_le == expected_payload_size)
        return HeaderKind::little_endian;
    return HeaderKind::invalid;
}

void write_header_crc(uint8_t* hdr_bytes, bool be) {
    std::memset(hdr_bytes + pso_hdr_crc_off, 0, 4);
    const uint32_t crc = crc32_bitwise(hdr_bytes, pso_hdr_size);
    store_u32(hdr_bytes + pso_hdr_crc_off, crc, be);
}

bool parse_system_seed_from_blocks(const uint8_t* blocks, size_t size, int32_t& seed_out, bool& be_out) {
    if (size < pso_hdr_size + pso_sys_size)
        return false;
    uint8_t sys[pso_sys_size];
    std::memcpy(sys, blocks + pso_hdr_size, sizeof sys);
    const uint32_t stored_be = sl_load_be32(sys);
    const uint32_t stored_le = sl_load_le32(sys);
    std::memset(sys, 0, 4);
    const uint32_t actual = crc32_bitwise(sys, sizeof sys);
    if (actual == stored_be) {
        be_out = true;
        seed_out = static_cast<int32_t>(sl_load_be32(sys + pso_sys_seed_off));
        return true;
    }
    if (actual == stored_le) {
        be_out = false;
        seed_out = static_cast<int32_t>(sl_load_le32(sys + pso_sys_seed_off));
        return true;
    }
    return false;
}

// Discovers seeds from any PSO_SYSTEM saves currently in g_view_store without touching kits/card's lock
// (sl_save_list + sl_save_load take only SaveStore's own mutex).
void discover_seeds_from_store() {
    sl_save_store store{0};
    {
        const std::lock_guard<std::mutex> lock(g_view_mutex);
        store = g_view_store;
    }
    if (!store.id)
        return;
    struct Names {
        std::vector<std::string> list;
    } names;
    (void)sl_save_list(
        store,
        [](void* user, const char* name) -> int {
            if (!name)
                return 0;
            const size_t n = std::strlen(name);
            if (n > 5 && name[n - 5] == '-' && name[n - 4] == 'f')
                static_cast<Names*>(user)->list.emplace_back(name);
            return 0;
        },
        &names);
    for (const std::string& name : names.list) {
        sl_save save{0};
        if (sl_save_load(store, name.c_str(), &save, nullptr) != SL_OK)
            continue;
        sl_save_section sec{};
        if (sl_save_find_section(save, "card.gci", &sec) == SL_OK && sec.data &&
            sec.size > SL_CARD_GCI_HEADER_SIZE + pso_hdr_size + pso_sys_size) {
            sl_card_dir_entry dir{};
            sl_card_dir_entry_decode(sec.data, &dir);
            if (std::strncmp(reinterpret_cast<const char*>(dir.file_name), "PSO_SYSTEM", SL_CARD_NAME_MAX_LEN) == 0) {
                const auto* p = static_cast<const uint8_t*>(sec.data) + SL_CARD_GCI_HEADER_SIZE;
                size_t avail = sec.size - SL_CARD_GCI_HEADER_SIZE;
                if (sec.version == 2 && avail > 4 && std::memcmp(p, "PSOS", 4) == 0) {
                    p += 4;
                    avail -= 4;
                }
                int32_t seed = 0;
                bool be = false;
                if (parse_system_seed_from_blocks(p, avail, seed, be))
                    remember_seed(seed);
            }
        }
        sl_save_release(save);
    }
}

bool try_decrypt_payload(const uint8_t* enc, size_t payload_size, size_t seed_off, bool be, int32_t serial_seed,
                         uint8_t* plain_out) {
    PsoSaveRng rng;
    rng.set_seed(serial_seed);
    rng.make_shuffle();
    rng.unshuffle(enc, plain_out, payload_size);
    rng.set_seed(serial_seed);
    rng.apply_sub_be(plain_out, payload_size);
    const int32_t cipher_seed = static_cast<int32_t>(load_u32(plain_out + seed_off, be));
    rng.set_seed(cipher_seed);
    rng.xor_be(plain_out, seed_off);

    const uint32_t stored_crc = load_u32(plain_out, be);
    std::memset(plain_out, 0, 4);
    const uint32_t actual_crc = crc32_bitwise(plain_out, payload_size);
    store_u32(plain_out, stored_crc, be);
    return actual_crc == stored_crc;
}

bool decrypt_payload_with_known_seeds(const uint8_t* enc, size_t payload_size, size_t seed_off, bool be,
                                      uint8_t* plain_out, int32_t& found_seed) {
    int32_t seeds[seed_ring_cap];
    size_t count = snapshot_seeds(seeds);
    for (size_t i = 0; i < count; ++i) {
        if (try_decrypt_payload(enc, payload_size, seed_off, be, seeds[i], plain_out)) {
            found_seed = seeds[i];
            return true;
        }
    }
    discover_seeds_from_store();
    count = snapshot_seeds(seeds);
    for (size_t i = 0; i < count; ++i) {
        if (try_decrypt_payload(enc, payload_size, seed_off, be, seeds[i], plain_out)) {
            found_seed = seeds[i];
            return true;
        }
    }
    return false;
}

void encrypt_payload_preserving_cipher_seed(uint8_t* plain, size_t payload_size, size_t seed_off, bool be,
                                            int32_t serial_seed, uint8_t* enc_out) {
    const int32_t cipher_seed = static_cast<int32_t>(load_u32(plain + seed_off, be));
    std::memset(plain, 0, 4);
    const uint32_t crc = crc32_bitwise(plain, payload_size);
    store_u32(plain, crc, be);

    PsoSaveRng rng;
    rng.set_seed(cipher_seed);
    rng.xor_be(plain, seed_off);
    rng.set_seed(serial_seed);
    rng.apply_sub_be(plain, payload_size);
    rng.set_seed(serial_seed);
    rng.make_shuffle();
    rng.permute(plain, enc_out, payload_size);
}

#if defined(PREBURST_HAS_SAVES_SCHEMA)

void convert_char_slot_console_to_host(CharacterFileSlot* host_slot, const void* console_slot) {
    pso_saves_CharacterFileSlot_from_console(host_slot, console_slot);
    // CharacterSaveRecord::guild_card is typed u8[144] in the header but holds a GuildCardEntry.
    const auto* src_gc = static_cast<const uint8_t*>(console_slot) + offsetof(CharacterFileSlot, record) +
                         offsetof(CharacterSaveRecord, guild_card);
    GuildCardEntry gc_host;
    pso_saves_GuildCardEntry_from_console(&gc_host, src_gc);
    std::memcpy(host_slot->record.guild_card, &gc_host, sizeof gc_host);
}

void convert_char_slot_host_to_console(void* console_slot, const CharacterFileSlot* host_slot) {
    pso_saves_CharacterFileSlot_to_console(console_slot, host_slot);
    GuildCardEntry gc_host;
    std::memcpy(&gc_host, host_slot->record.guild_card, sizeof gc_host);
    auto* dst_gc = static_cast<uint8_t*>(console_slot) + offsetof(CharacterFileSlot, record) +
                   offsetof(CharacterSaveRecord, guild_card);
    pso_saves_GuildCardEntry_to_console(dst_gc, &gc_host);
}

void convert_char_file_console_to_host(CharacterFile* host_file, const void* console_file) {
    pso_saves_CharacterFile_from_console(host_file, console_file);
    for (int i = 0; i < 7; ++i) {
        const auto* src_slot = static_cast<const uint8_t*>(console_file) + offsetof(CharacterFile, slots) +
                               size_t{static_cast<size_t>(i)} * sizeof(CharacterFileSlot);
        const auto* src_gc = src_slot + offsetof(CharacterFileSlot, record) + offsetof(CharacterSaveRecord, guild_card);
        GuildCardEntry gc_host;
        pso_saves_GuildCardEntry_from_console(&gc_host, src_gc);
        std::memcpy(host_file->slots[i].record.guild_card, &gc_host, sizeof gc_host);
    }
}

void convert_char_file_host_to_console(void* console_file, const CharacterFile* host_file) {
    pso_saves_CharacterFile_to_console(console_file, host_file);
    for (int i = 0; i < 7; ++i) {
        GuildCardEntry gc_host;
        std::memcpy(&gc_host, host_file->slots[i].record.guild_card, sizeof gc_host);
        auto* dst_slot = static_cast<uint8_t*>(console_file) + offsetof(CharacterFile, slots) +
                         size_t{static_cast<size_t>(i)} * sizeof(CharacterFileSlot);
        auto* dst_gc = dst_slot + offsetof(CharacterFileSlot, record) + offsetof(CharacterSaveRecord, guild_card);
        pso_saves_GuildCardEntry_to_console(dst_gc, &gc_host);
    }
}

void system_to_host(void*, const sl_card_dir_entry*, const void* console, void* host, uint32_t length) {
    std::memcpy(host, console, length);
    const auto* src = static_cast<const uint8_t*>(console);
    auto* dst = static_cast<uint8_t*>(host);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_sys_size));
    if (kind == HeaderKind::little_endian) {
        // Legacy pre:burst PC save: pass through untouched and record its seed for PSO_CHARACTER / PSO_GUILDCARD.
        int32_t seed = 0;
        bool be = false;
        if (parse_system_seed_from_blocks(src, length, seed, be))
            remember_seed(seed);
        return;
    }
    if (kind != HeaderKind::big_endian)
        return;

    // Verify SystemSaveData BE CRC before converting so damaged saves stay damaged.
    int32_t seed = 0;
    bool be = false;
    if (!parse_system_seed_from_blocks(src, length, seed, be) || !be)
        return;
    remember_seed(seed);

    CardSaveHeader hdr_host{};
    pso_saves_CardSaveHeader_from_console(&hdr_host, src);
    std::memcpy(dst, &hdr_host, sizeof hdr_host);
    write_header_crc(dst, false);

    SystemSaveData sys_host{};
    pso_saves_SystemSaveData_from_console(&sys_host, src + pso_hdr_size);
    sys_host.checksum = 0;
    std::memcpy(dst + pso_hdr_size, &sys_host, sizeof sys_host);
    const uint32_t host_crc = crc32_bitwise(dst + pso_hdr_size, pso_sys_size);
    sl_store_le32(dst + pso_hdr_size, host_crc);
}

void system_to_console(void*, const sl_card_dir_entry*, const void* host, void* console, uint32_t length) {
    std::memcpy(console, host, length);
    const auto* src = static_cast<const uint8_t*>(host);
    auto* dst = static_cast<uint8_t*>(console);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_sys_size));
    if (kind != HeaderKind::little_endian) {
        if (kind == HeaderKind::big_endian) {
            int32_t seed = 0;
            bool be = false;
            if (parse_system_seed_from_blocks(src, length, seed, be))
                remember_seed(seed);
        }
        return;
    }

    int32_t seed = 0;
    bool be = false;
    if (!parse_system_seed_from_blocks(src, length, seed, be) || be)
        return;
    remember_seed(seed);

    CardSaveHeader hdr_host{};
    std::memcpy(&hdr_host, src, sizeof hdr_host);
    pso_saves_CardSaveHeader_to_console(dst, &hdr_host);
    write_header_crc(dst, true);

    SystemSaveData sys_host{};
    std::memcpy(&sys_host, src + pso_hdr_size, sizeof sys_host);
    pso_saves_SystemSaveData_to_console(dst + pso_hdr_size, &sys_host);
    std::memset(dst + pso_hdr_size, 0, 4);
    const uint32_t be_crc = crc32_bitwise(dst + pso_hdr_size, pso_sys_size);
    sl_store_be32(dst + pso_hdr_size, be_crc);
}

void character_to_host(void*, const sl_card_dir_entry*, const void* console, void* host, uint32_t length) {
    std::memcpy(host, console, length);
    const auto* src = static_cast<const uint8_t*>(console);
    auto* dst = static_cast<uint8_t*>(host);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_char_size));
    if (kind != HeaderKind::big_endian)
        return;

    std::vector<uint8_t> console_plain(pso_char_size);
    int32_t serial_seed = 0;
    if (!decrypt_payload_with_known_seeds(src + pso_hdr_size, pso_char_size, pso_char_seed_off, true,
                                          console_plain.data(), serial_seed))
        return;

    CardSaveHeader hdr_host{};
    pso_saves_CardSaveHeader_from_console(&hdr_host, src);
    std::memcpy(dst, &hdr_host, sizeof hdr_host);
    write_header_crc(dst, false);

    auto host_file = std::make_unique<CharacterFile>();
    convert_char_file_console_to_host(host_file.get(), console_plain.data());
    auto host_plain = std::make_unique<uint8_t[]>(pso_char_size);
    std::memcpy(host_plain.get(), host_file.get(), pso_char_size);
    encrypt_payload_preserving_cipher_seed(host_plain.get(), pso_char_size, pso_char_seed_off, false, serial_seed,
                                           dst + pso_hdr_size);
}

void character_to_console(void*, const sl_card_dir_entry*, const void* host, void* console, uint32_t length) {
    std::memcpy(console, host, length);
    const auto* src = static_cast<const uint8_t*>(host);
    auto* dst = static_cast<uint8_t*>(console);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_char_size));
    if (kind != HeaderKind::little_endian)
        return;

    std::vector<uint8_t> host_plain(pso_char_size);
    int32_t serial_seed = 0;
    if (!decrypt_payload_with_known_seeds(src + pso_hdr_size, pso_char_size, pso_char_seed_off, false,
                                          host_plain.data(), serial_seed))
        return;

    CardSaveHeader hdr_host{};
    std::memcpy(&hdr_host, src, sizeof hdr_host);
    pso_saves_CardSaveHeader_to_console(dst, &hdr_host);
    write_header_crc(dst, true);

    auto host_file = std::make_unique<CharacterFile>();
    std::memcpy(host_file.get(), host_plain.data(), pso_char_size);
    std::vector<uint8_t> console_plain(pso_char_size, 0);
    convert_char_file_host_to_console(console_plain.data(), host_file.get());
    encrypt_payload_preserving_cipher_seed(console_plain.data(), pso_char_size, pso_char_seed_off, true, serial_seed,
                                           dst + pso_hdr_size);
}

void guild_to_host(void*, const sl_card_dir_entry*, const void* console, void* host, uint32_t length) {
    std::memcpy(host, console, length);
    const auto* src = static_cast<const uint8_t*>(console);
    auto* dst = static_cast<uint8_t*>(host);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_guild_size));
    if (kind != HeaderKind::big_endian)
        return;

    std::vector<uint8_t> console_plain(pso_guild_size);
    int32_t serial_seed = 0;
    if (!decrypt_payload_with_known_seeds(src + pso_hdr_size, pso_guild_size, pso_guild_seed_off, true,
                                          console_plain.data(), serial_seed))
        return;

    CardSaveHeader hdr_host{};
    pso_saves_CardSaveHeader_from_console(&hdr_host, src);
    std::memcpy(dst, &hdr_host, sizeof hdr_host);
    write_header_crc(dst, false);

    auto host_guild = std::make_unique<GuildCardSaveData>();
    pso_saves_GuildCardSaveData_from_console(host_guild.get(), console_plain.data());
    auto host_plain = std::make_unique<uint8_t[]>(pso_guild_size);
    std::memcpy(host_plain.get(), host_guild.get(), pso_guild_size);
    encrypt_payload_preserving_cipher_seed(host_plain.get(), pso_guild_size, pso_guild_seed_off, false, serial_seed,
                                           dst + pso_hdr_size);
}

void guild_to_console(void*, const sl_card_dir_entry*, const void* host, void* console, uint32_t length) {
    std::memcpy(console, host, length);
    const auto* src = static_cast<const uint8_t*>(host);
    auto* dst = static_cast<uint8_t*>(console);
    const HeaderKind kind = inspect_header(src, length, static_cast<uint32_t>(pso_guild_size));
    if (kind != HeaderKind::little_endian)
        return;

    std::vector<uint8_t> host_plain(pso_guild_size);
    int32_t serial_seed = 0;
    if (!decrypt_payload_with_known_seeds(src + pso_hdr_size, pso_guild_size, pso_guild_seed_off, false,
                                          host_plain.data(), serial_seed))
        return;

    CardSaveHeader hdr_host{};
    std::memcpy(&hdr_host, src, sizeof hdr_host);
    pso_saves_CardSaveHeader_to_console(dst, &hdr_host);
    write_header_crc(dst, true);

    auto host_guild = std::make_unique<GuildCardSaveData>();
    std::memcpy(host_guild.get(), host_plain.data(), pso_guild_size);
    std::vector<uint8_t> console_plain(pso_guild_size, 0);
    pso_saves_GuildCardSaveData_to_console(console_plain.data(), host_guild.get());
    encrypt_payload_preserving_cipher_seed(console_plain.data(), pso_guild_size, pso_guild_seed_off, true, serial_seed,
                                           dst + pso_hdr_size);
}

const sl_memcard_view g_pso_views[] = {
    {"PSO_SYSTEM", system_to_host, system_to_console, nullptr},
    {"PSO_CHARACTER", character_to_host, character_to_console, nullptr},
    {"PSO_GUILD", guild_to_host, guild_to_console, nullptr},
};

#endif // PREBURST_HAS_SAVES_SCHEMA

} // namespace

extern "C" void preburst_card_views_set_store(uint32_t save_store_id) {
    const std::lock_guard<std::mutex> lock(g_view_mutex);
    g_view_store = sl_save_store{save_store_id};
    if (!save_store_id) {
        g_seed_count = 0;
        std::memset(g_seed_ring, 0, sizeof g_seed_ring);
    }
}

extern "C" void preburst_card_views_remember_seed(int32_t serial_seed) { remember_seed(serial_seed); }

extern "C" void preburst_card_views(const sl_memcard_view** out, uint32_t* count) {
#if defined(PREBURST_HAS_SAVES_SCHEMA)
    if (out)
        *out = g_pso_views;
    if (count)
        *count = static_cast<uint32_t>(sizeof g_pso_views / sizeof g_pso_views[0]);
#else
    if (out)
        *out = nullptr;
    if (count)
        *count = 0;
#endif
}

extern "C" int preburst_card_convert_character_slot(const uint8_t* src, int src_big_endian, uint8_t* dst,
                                                    int dst_big_endian) {
    if (!src || !dst)
        return 0;
    if ((src_big_endian != 0) == (dst_big_endian != 0)) {
        std::memcpy(dst, src, sizeof(CharacterFileSlot));
        return 1;
    }
#if defined(PREBURST_HAS_SAVES_SCHEMA)
    if (src_big_endian && !dst_big_endian) {
        CharacterFileSlot tmp;
        convert_char_slot_console_to_host(&tmp, src);
        std::memcpy(dst, &tmp, sizeof tmp);
        return 1;
    }
    if (!src_big_endian && dst_big_endian) {
        CharacterFileSlot tmp;
        std::memcpy(&tmp, src, sizeof tmp);
        convert_char_slot_host_to_console(dst, &tmp);
        return 1;
    }
#endif
    return 0;
}

extern "C" void preburst_card_migrate_legacy_store(uint32_t save_store_id) {
#if defined(PREBURST_HAS_SAVES_SCHEMA)
    if (!save_store_id)
        return;
    const sl_save_store store{save_store_id};
    preburst_card_views_set_store(save_store_id);

    std::vector<std::string> cards;
    (void)sl_memcard_store_cards(
        store,
        [](void* user, const char* card) -> int {
            if (card && card[0])
                static_cast<std::vector<std::string>*>(user)->emplace_back(card);
            return 0;
        },
        &cards);

    for (const std::string& card_name : cards) {
        struct CardFileCopy {
            sl_card_dir_entry entry{};
            std::vector<uint8_t> gci;
        };
        std::vector<CardFileCopy> files;
        (void)sl_memcard_store_files(
            store, card_name.c_str(),
            [](void* user, uint32_t, const sl_card_dir_entry* entry, const void* gci, size_t size) -> int {
                if (!entry || !gci || size <= SL_CARD_GCI_HEADER_SIZE)
                    return 0;
                CardFileCopy copy;
                copy.entry = *entry;
                const auto* b = static_cast<const uint8_t*>(gci);
                copy.gci.assign(b, b + size);
                static_cast<std::vector<CardFileCopy>*>(user)->push_back(std::move(copy));
                return 0;
            },
            &files);

        // First locate PSO_SYSTEM to learn serial_seed and see if this card holds legacy little-endian saves.
        bool upgraded_any = false;
        for (const CardFileCopy& f : files) {
            if (std::strncmp(reinterpret_cast<const char*>(f.entry.file_name), "PSO_SYSTEM", SL_CARD_NAME_MAX_LEN) != 0)
                continue;
            const uint8_t* blocks = f.gci.data() + SL_CARD_GCI_HEADER_SIZE;
            const size_t blocks_sz = f.gci.size() - SL_CARD_GCI_HEADER_SIZE;
            int32_t seed = 0;
            bool be = false;
            if (parse_system_seed_from_blocks(blocks, blocks_sz, seed, be))
                remember_seed(seed);
        }

        for (CardFileCopy& f : files) {
            const char* fname = reinterpret_cast<const char*>(f.entry.file_name);
            const uint8_t* blocks = f.gci.data() + SL_CARD_GCI_HEADER_SIZE;
            const size_t blocks_sz = f.gci.size() - SL_CARD_GCI_HEADER_SIZE;
            if (blocks_sz > UINT32_MAX)
                continue;
            std::vector<uint8_t> converted_gci = f.gci;
            uint8_t* dst_blocks = converted_gci.data() + SL_CARD_GCI_HEADER_SIZE;
            bool need_write = false;
            if (std::strncmp(fname, "PSO_SYSTEM", SL_CARD_NAME_MAX_LEN) == 0 &&
                inspect_header(blocks, blocks_sz, static_cast<uint32_t>(pso_sys_size)) == HeaderKind::little_endian) {
                system_to_console(nullptr, &f.entry, blocks, dst_blocks, static_cast<uint32_t>(blocks_sz));
                need_write = inspect_header(dst_blocks, blocks_sz, static_cast<uint32_t>(pso_sys_size)) ==
                             HeaderKind::big_endian;
            } else if (std::strncmp(fname, "PSO_CHARACTER", SL_CARD_NAME_MAX_LEN) == 0 &&
                       inspect_header(blocks, blocks_sz, static_cast<uint32_t>(pso_char_size)) ==
                           HeaderKind::little_endian) {
                character_to_console(nullptr, &f.entry, blocks, dst_blocks, static_cast<uint32_t>(blocks_sz));
                need_write = inspect_header(dst_blocks, blocks_sz, static_cast<uint32_t>(pso_char_size)) ==
                             HeaderKind::big_endian;
            } else if (std::strncmp(fname, "PSO_GUILD", 9) == 0 &&
                       inspect_header(blocks, blocks_sz, static_cast<uint32_t>(pso_guild_size)) ==
                           HeaderKind::little_endian) {
                guild_to_console(nullptr, &f.entry, blocks, dst_blocks, static_cast<uint32_t>(blocks_sz));
                need_write = inspect_header(dst_blocks, blocks_sz, static_cast<uint32_t>(pso_guild_size)) ==
                             HeaderKind::big_endian;
            }
            if (need_write) {
                const sl_memcard_result mr =
                    sl_memcard_store_add_gci(store, card_name.c_str(), converted_gci.data(), converted_gci.size(),
                                             SL_MEMCARD_STORE_REPLACE, nullptr);
                if (mr == SL_MEMCARD_READY)
                    upgraded_any = true;
            }
        }
        if (upgraded_any)
            SL_INFO("preburst.card", "upgraded legacy PC card \"%s\" to GameCube big-endian format", card_name.c_str());
    }
#else
    (void)save_store_id;
#endif
}

extern u8 controller_reset_requested;

extern "C" void preburst_card_request_soft_reset(void) { controller_reset_requested = 1; }
