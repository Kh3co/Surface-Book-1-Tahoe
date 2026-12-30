Standalone driver state tests with mock OS and firmware interfaces. Compile fixture10.cpp with -DOLD=1 and fixture11.cpp with -DOLD=0 using a C++14 compiler.
fixture12.cpp covers Test12 private address firmware transactions with mocks.
fixture12scan.cpp covers WCL scan and deferred association with mocks. Build with -std=gnu++14 -DVER=12 -I AirportMarvell/WCL.
