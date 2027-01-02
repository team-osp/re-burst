// sonar-override: psov3 .text:0x801E08CC portability
// TProtocol's operator delete, which TLobby's constructor also needs: a host's new-expression calls the class's
// operator delete when the constructor throws. TProtocol.h still declares it `static inline` while
// TProtocolLateHelpers.h (included only by TProtocol.cpp) defines it with SHARED_INLINE, so GCC/Clang still treat it
// as an inline function and emit no out-of-line copy for TLobby.cpp. Marked used, it is emitted from TProtocol.cpp,
// where TLobby's reference finds it; the body is the game's. Retired when TProtocol.h drops `inline` from the
// declaration as well.
__attribute__((used)) inline void TProtocol::operator delete(void *ptr) {
    obj_heap->heap_free(ptr);
}
