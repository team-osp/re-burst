// sonar-override: psov3 .text:0x80079098 portability
// TSocket's destructor is defined `inline` in TSocketInlines.h, which only TUdpSocket.cpp includes, so CodeWarrior
// emits TSocket's vtable and a weak destructor copy there. On GCC/Clang an inline destructor in a header is not
// emitted out of line for other units (TTcpSocket in TProtocol.cpp, preburst_net). Defining it out of line here (in
// the one unit that includes TSocketInlines.h) emits both the destructor and TSocket's vtable cleanly.
TSocket::~TSocket() {}
