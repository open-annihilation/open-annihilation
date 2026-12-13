# Kingdoms network transport

Target `oa-kingdoms-netgame-transport`, header `oa/kingdoms/netgame/transport.hpp`, namespace `oa::kingdoms::netgame::transport`.

Five units, none with a routine to implement. Each has a header, a source and a test, and each source registers an empty list:

| Unit | Header | Source |
| --- | --- | --- |
| route | `transport/route.hpp` | `src/net-transport-01.cpp` |
| condenser | `transport/condenser.hpp` | `src/net-transport-02.cpp` |
| receive | `transport/receive.hpp` | `src/net-transport-03.cpp` |
| session | `transport/session.hpp` | `src/net-transport-04.cpp` |
| compress | `transport/compress.hpp` | `src/net-transport-05.cpp` |

`not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-netgame-transport` prints those names and checks that the call ends the program.
