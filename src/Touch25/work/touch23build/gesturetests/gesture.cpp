#include <stdio.h>
#include <stdlib.h>
#include "SB1Gesture.hpp"

using G = SB1Gesture;
using Time = unsigned long long;
struct Event { G::Action action; int x, y; unsigned finger; };
static const char *scenario;
static unsigned total;
static unsigned sequence;

#define REQUIRE(x) do { if (!(x)) { \
    fprintf(stderr, "%s: line %d, sequence %u: %s\n", scenario, __LINE__, sequence, #x); \
    exit(1); } } while (0)

struct Stream {
    G g;
    Event events[32]{};
    unsigned size = 0;
    bool left = false, right = false, multi = false;

    void input(Time time, unsigned count, int x=0, int y=0, unsigned finger=0, bool cancel=false) {
        g.input(count,x,y,finger,time,cancel,[&](G::Action action,int px,int py,unsigned id) {
            REQUIRE(size < 32);
            events[size++] = {action,px,py,id};
            switch (action) {
                case G::Hover: REQUIRE(!left && !right && !multi); break;
                // During drag, repeated LeftDown means moving with the button held.
                case G::LeftDown: REQUIRE(!right && !multi); left=true; break;
                case G::LeftUp: REQUIRE(left); left=false; break;
                case G::RightDown: REQUIRE(!left && !right && !multi); right=true; break;
                case G::RightUp: REQUIRE(right); right=false; break;
                case G::BeginMulti: REQUIRE(!left && !right && !multi); multi=true; break;
                case G::Multi: REQUIRE(multi); break;
                case G::EndMulti: REQUIRE(multi); multi=false; break;
            }
        });
        REQUIRE(left == (g.phase == G::Drag));
        REQUIRE(right == (g.phase == G::Right));
        REQUIRE(multi == (g.phase == G::Multiple));
        if (count == 0) REQUIRE(g.phase == G::Idle);
    }

    void check(const Event *wanted, unsigned count, int line) {
        if (size != count) fprintf(stderr,"line %d: got %u events, expected %u\n",line,size,count);
        REQUIRE(size == count);
        for (unsigned i=0;i<size;i++) {
            Event a=events[i], b=wanted[i];
            if (a.action!=b.action || a.x!=b.x || a.y!=b.y || a.finger!=b.finger) {
                fprintf(stderr, "%s: line %d event %u got (%d,%d,%d,%u), expected (%d,%d,%d,%u)\n",
                        scenario,line,i,a.action,a.x,a.y,a.finger,b.action,b.x,b.y,b.finger);
                exit(1);
            }
        }
        size=0;
    }
};
#define EXPECT(...) do { const Event e[] = {__VA_ARGS__}; \
    s.check(e, sizeof(e)/sizeof(Event), __LINE__); } while (0)
#define CASE(name) scenario = name; ++total; Stream s

static void examples() {
    {
        CASE("tap with jitter, no repeat after lift");
        s.input(0,0);
        s.input(10,1,2000,3000,3);
        s.input(20,1,2395,2410,3);
        EXPECT({G::Hover,2000,3000,3});
        s.input(659,0);
        s.input(700,0);
        EXPECT({G::LeftDown,2000,3000,3},{G::LeftUp,2000,3000,3});
    }
    {
        CASE("two nearby taps, exactly two clicks");
        s.input(10,1,2000,3000,3);
        s.input(50,0);
        s.input(430,1,2020,3010,7);
        s.input(495,0);
        EXPECT({G::Hover,2000,3000,3},{G::LeftDown,2000,3000,3},{G::LeftUp,2000,3000,3},
               {G::Hover,2000,3000,7},{G::LeftDown,2000,3000,7},{G::LeftUp,2000,3000,7});
    }
    {
        CASE("late or distant taps retain their own coordinates");
        s.input(1,1,1000,1000,0); s.input(55,0);
        s.input(436,1,1100,1100,1); s.input(500,0);
        s.input(540,1,1496,1100,2); s.input(620,0);
        EXPECT({G::Hover,1000,1000,0},{G::LeftDown,1000,1000,0},{G::LeftUp,1000,1000,0},
               {G::Hover,1100,1100,1},{G::LeftDown,1100,1100,1},{G::LeftUp,1100,1100,1},
               {G::Hover,1496,1100,2},{G::LeftDown,1496,1100,2},{G::LeftUp,1496,1100,2});
    }
    {
        CASE("stationary hold with no intermediate reports");
        const Time t=0xffffffffULL-30;
        s.input(t,1,65535,0,9);
        s.input(t+650,0);
        EXPECT({G::Hover,65535,0,9},{G::RightDown,65535,0,9},{G::RightUp,65535,0,9});
    }
    {
        CASE("sustained right click only once");
        s.input(50,1,880,771,1);
        s.input(699,1,881,772,1);
        EXPECT({G::Hover,880,771,1});
        s.input(700,1,880,771,1);
        s.input(800,1,880,771,1);
        s.input(1500,1,51000,45000,1);
        s.input(1510,0);
        EXPECT({G::RightDown,880,771,1},{G::RightUp,880,771,1});
    }
    {
        CASE("drag, repeated sample, lift at last point");
        s.input(10,1,64000,5000,4);
        s.input(20,1,63604,5000,4);
        s.input(30,1,63604,5000,4);
        s.input(960,1,0,65535,4);
        s.input(990,0);
        EXPECT({G::Hover,64000,5000,4},{G::LeftDown,64000,5000,4},
               {G::LeftDown,63604,5000,4},{G::LeftDown,0,65535,4},{G::LeftUp,0,65535,4});
    }
    {
        CASE("two fingers after pending first, wait for final lift");
        s.input(1,1,400,600,1);
        s.input(8,2,400,601,1);
        s.input(15,2,500,702,1);
        s.input(28,1,810,1210,3);
        REQUIRE(s.g.phase==G::WaitForLift);
        s.input(750,1,50000,30000,3);
        s.input(780,0);
        EXPECT({G::Hover,400,600,1},{G::BeginMulti,400,601,1},{G::Multi,0,0,0},
               {G::Multi,0,0,0},{G::EndMulti,0,0,0});
        s.input(820,1,2000,3000,4); s.input(880,0);
        EXPECT({G::Hover,2000,3000,4},{G::LeftDown,2000,3000,4},{G::LeftUp,2000,3000,4});
    }
    {
        CASE("drag hands off to two fingers");
        s.input(1,1,0,0,3);
        s.input(2,1,0,591,3);
        s.input(3,2,55,700,4);
        s.input(4,0);
        EXPECT({G::Hover,0,0,3},{G::LeftDown,0,0,3},{G::LeftDown,0,591,3},{G::LeftUp,0,591,3},
               {G::BeginMulti,55,700,4},{G::Multi,0,0,0},{G::EndMulti,0,0,0});
    }
    {
        CASE("right click hands off to multi");
        s.input(0,1,20,30,2);
        s.input(650,1,20,30,2);
        s.input(700,2,500,400,2);
        s.input(800,0);
        EXPECT({G::Hover,20,30,2},{G::RightDown,20,30,2},{G::RightUp,20,30,2},
               {G::BeginMulti,500,400,2},{G::Multi,0,0,0},{G::EndMulti,0,0,0});
    }
    {
        CASE("cancel pending, drag, hold, multi and repeated cancel");
        s.input(0,1,20,30,1); s.input(300,0,0,0,0,true);
        EXPECT({G::Hover,20,30,1});
        s.input(400,1,20,30,1); s.input(450,1,20,930,1); s.input(500,0,0,0,0,true);
        EXPECT({G::Hover,20,30,1},{G::LeftDown,20,30,1},{G::LeftDown,20,930,1},{G::LeftUp,20,930,1});
        s.input(550,1,30,90,2); s.input(1200,1,30,90,2); s.input(1250,0,0,0,0,true);
        EXPECT({G::Hover,30,90,2},{G::RightDown,30,90,2},{G::RightUp,30,90,2});
        s.input(1300,2,80,90,1); s.input(1350,0,0,0,0,true); s.input(1400,0,0,0,0,true);
        EXPECT({G::BeginMulti,80,90,1},{G::Multi,0,0,0},{G::EndMulti,0,0,0});
        REQUIRE(s.g.tapped==0);
    }
}

// Translate every stream of six samples drawn from this small action set.
// Check balanced gesture ownership and idempotent release after each stream.
static void sequences() {
    scenario = "balanced ownership";
    const unsigned base=7;
    unsigned count=1;
    for (unsigned i=0; i<6; ++i) count*=base;
    for (sequence=0; sequence<count; ++sequence) {
        Stream s;
        Time t=0;
        unsigned code=sequence;
        for (unsigned i=0; i<6; ++i,code/=base) {
            t+=15;
            switch(code%base) {
                case 0: s.input(t,0); break;
                case 1: s.input(t,1,999,500,1); break;
                case 2: s.input(t,1,5555,3333,1); break;
                case 3: t+=670; s.input(t,1,999,500,1); break;
                case 4: s.input(t,2,998,499,1); break;
                case 5: s.input(t,0,0,0,0,true); break;
                case 6: s.input(t,10,600,800,4); break;
            }
        }
        s.input(t+2,0);
        unsigned n=s.size;
        s.input(t+3,0);
        REQUIRE(s.size==n && !s.left && !s.right && !s.multi);
    }
}

int main() {
    examples();
    sequences();
    printf("PASS %u gesture scenarios and %u input sequences\n",total,sequence);
}
