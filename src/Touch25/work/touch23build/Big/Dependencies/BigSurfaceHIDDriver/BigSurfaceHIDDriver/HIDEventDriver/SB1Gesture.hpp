#pragma once

// Coordinates use the HID absolute 0...65535 range. Times are monotonic ms.
// Emit just one down/up per tap. macOS applies its own double-click interval.
struct SB1Gesture {
    enum Phase { Idle, Pending, Drag, Right, Multiple, WaitForLift } phase = Idle;
    enum Action { Hover, LeftDown, LeftUp, RightDown, RightUp, BeginMulti, Multi, EndMulti };
    int sx=0, sy=0, x=0, y=0;
    unsigned id=0;
    unsigned long long start=0, tapped=0;
    int tapX=0, tapY=0;
    static bool far(int dx, int dy) {
        return dx < -395 || dx > 395 || dy < -590 || dy > 590;
    }
    template <class Send>
    void input(unsigned n, int px, int py, unsigned finger, unsigned long long ms, bool cancel, Send send) {
        if (cancel) {
            if (phase==Drag) send(LeftUp,x,y,id);
            if (phase==Right) send(RightUp,x,y,id);
            if (phase==Multiple) send(EndMulti,0,0,0);
            phase=Idle;
            tapped=0;
            if (!n) return;
        }
        if (n>=2) {
            if (phase==Drag) send(LeftUp,x,y,id);
            if (phase==Right) send(RightUp,x,y,id);
            if (phase!=Multiple) send(BeginMulti,px,py,finger);
            phase=Multiple;
            tapped=0;
            send(Multi,0,0,0);
            return;
        }
        if (phase==Multiple) {
            send(EndMulti,0,0,0);
            phase=WaitForLift;
        }
        if (phase==WaitForLift) {
            if (!n) phase=Idle;
            return;
        }
        if (!n) {
            if (phase==Pending) {
                if (ms-start>=650) {
                    send(RightDown,sx,sy,id);
                    send(RightUp,sx,sy,id);
                    tapped=0;
                } else {
                    send(LeftDown,sx,sy,id);
                    send(LeftUp,sx,sy,id);
                    tapped=ms; tapX=sx; tapY=sy;
                }
            } else if (phase==Drag) send(LeftUp,x,y,id);
            else if (phase==Right) send(RightUp,sx,sy,id);
            phase=Idle;
            return;
        }
        if (phase==Idle) {
            id=finger;
            sx=x=px; sy=y=py; start=ms;
            if (tapped && ms-tapped<=380 && !far(px-tapX,py-tapY)) {
                sx=tapX; sy=tapY;
            }
            phase=Pending;
            send(Hover,sx,sy,id);
            return;
        }
        if (phase==Pending) {
            if (far(px-sx,py-sy)) {
                phase=Drag; tapped=0;
                send(LeftDown,sx,sy,id);
            } else if (ms-start>=650) {
                phase=Right; tapped=0;
                send(RightDown,sx,sy,id);
            }
        }
        if (phase==Drag && (x!=px || y!=py)) {
            x=px; y=py;
            send(LeftDown,x,y,id);
        }
    }
};
