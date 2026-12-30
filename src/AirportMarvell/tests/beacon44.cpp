#include <assert.h>
#include "BeaconDelta.hpp"
int main() {
    AirportWCL::BeaconDelta b{};
    uint32_t t;
    assert(!b.push(3,100,100,700,4,t));
    assert(b.push(3,2100,2500,719,5,t)==19 && t==20);
    assert(!b.push(3,2100,2900,719,5,t));
    assert(!b.push(3,4100,4100,719,10,t));
    assert(!b.push(3,6100,11400,737,10,t));
    assert(!b.push(3,13000,13000,750,10,t));
    assert(!b.push(5,15000,15000,802,10,t));
    assert(!b.push(5,17000,17000,1,0,t));
    assert(b.push(5,19000,19000,21,0,t)==20 && t==20);
    assert(!b.push(5,18500,19000,16,0,t));
    assert(!b.push(5,21000,20000,42,0,t));
    assert(!b.push(0,22000,22000,68,0,t));
    assert(b.push(5,23000,23000,60,0,t)==39 && t==39);
    for(unsigned i=1;i<=180;i++) {
       assert(b.push(5,23000+i*2000,23000+i*2000,60+i*19,0,t)==19 && t==19);
    }
}
