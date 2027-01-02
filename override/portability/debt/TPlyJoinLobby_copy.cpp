// sonar-override: psov3 .text:0x801E0A9C portability name __ct__13TPlyJoinLobbyFRC13TPlyJoinLobby
// TPlyJoinLobby's copy constructor, which TProtocol's recv_burst_lobby, recv_burst_game and recv_start_lobby2 call to
// copy a join packet. The decompilation defines it as a C function under CodeWarrior's mangled name, so that the
// console's build emits it with the constructor's symbol; a host's compiler mangles the constructor its own way and
// Here it is the constructor, copying field by field as the console's does. pso-decomp could make it the class's own
// constructor (pso-decomp-host-link-5edc8786.md, 1), which retires this override.
#include <new>

TPlyJoinLobby::TPlyJoinLobby(const TPlyJoinLobby &other) {
    TPlyJoinLobbyEntry *d = entries;
    const TPlyJoinLobbyEntry *s = other.entries;
    __memcpy(&header, &other.header, sizeof(header));
    client_id = other.client_id;
    leader_id = other.leader_id;
    disable_udp = other.disable_udp;
    lobby_number = other.lobby_number;
    block_number = other.block_number;
    enable_battle_mode = other.enable_battle_mode;
    event = other.event;
    enable_voice_chat = other.enable_voice_chat;
    unused1 = other.unused1;
    unused2 = other.unused2;
    unused3 = other.unused3;
    unused4 = other.unused4;
    do {
        new (d) TPlyJoinLobbyEntry(*s);
        d++;
        s++;
    } while (d < entries + ARRAY_COUNT(entries));
}
