"""Offline simple-orientation reference for Windows-aligned acceleration.
No access to devices or display settings. Does not implement the motion filter.
"""
import math
from enum import IntEnum

class Orientation(IntEnum):
    NORMAL = 0
    CCW90 = 1
    CCW180 = 2
    CCW270 = 3
    FACE_UP = 4
    FACE_DOWN = 5

def candidate(x, y, z, *, initial=False):
    """Classify a stable sample in g. None means keep the last orientation."""
    if not all(map(math.isfinite, (x, y, z))) or math.hypot(x,y,z) < 1e-4:
        return None
    # Thresholds in SensorService 10.0.28000.1643. Compare without division.
    hi, lo, upright, flat = (1.,1.,.70,.70) if initial else (1.74,.57,.84,.57)
    a, b, c = abs(x), abs(y), abs(z)
    if b > hi*a and b > upright*c:
        return Orientation.NORMAL if y < 0 else Orientation.CCW180
    if b < lo*a and a > upright*c:
        return Orientation.CCW90 if x < 0 else Orientation.CCW270
    if max(a,b) < flat*c:
        return Orientation.FACE_UP if z < 0 else Orientation.FACE_DOWN
    return None

if __name__ == "__main__":
    for n, xyz in enumerate([(0,-1,0),(-1,0,0),(0,1,0),(1,0,0),(0,0,-1),(0,0,1)]):
        assert candidate(*xyz) == Orientation(n)
    for deg, code in [(29,0),(31,None),(45,None),(59,None),(61,1)]:
        rad = math.radians(deg)
        assert candidate(-math.sin(rad),-math.cos(rad),0) == code
    assert candidate(-.6,-.8,0,initial=True) == Orientation.NORMAL
    assert candidate(-.6,-.8,0) is None
    assert candidate(0,0,0) is None
    assert candidate(0,math.nan,1) is None
    print("15 offline checks passed")

