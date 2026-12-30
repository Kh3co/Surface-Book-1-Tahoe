"""Run in place, offline, against the current SB1Gesture.hpp. No macOS SDK needed."""
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
header = (here.parent / "Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver"
          / "HIDEventDriver/SB1Gesture.hpp")
zig = here.parents[1] / "occheck/zig/ziglang/zig.exe"
sha = hashlib.sha256(header.read_bytes()).hexdigest()
print(f"SB1Gesture.hpp SHA256 {sha}", flush=True)

with tempfile.TemporaryDirectory(prefix="test-", dir=here) as temp:
    env = os.environ.copy()
    env.update(TEMP=temp, TMP=temp, TMPDIR=temp,
               ZIG_GLOBAL_CACHE_DIR=str(Path(temp) / "global"),
               ZIG_LOCAL_CACHE_DIR=str(Path(temp) / "local"))
    def run(*args):
        subprocess.run(args, check=True, cwd=temp, env=env)
    test = Path(temp) / ("test.exe" if os.name == "nt" else "test")
    flags = ("-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
             "-fno-exceptions", "-fno-rtti", "-I", header.parent, here / "gesture.cpp")
    if zig.exists():
        # No C++ standard library needed. Use the C driver to link.
        run(zig, "c++", *flags, "-c", "-o", "gesture.o")
        run(zig, "cc", "gesture.o", "-o", test)
    else:
        run(shutil.which("c++") or "clang++", *flags, "-o", test)
    run(test)
    if hashlib.sha256(header.read_bytes()).hexdigest() != sha:
        raise SystemExit("Header changed during test. Please rerun.")
