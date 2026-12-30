"""Use the same toolchain as Test15. Only the HID plug-in is rebuilt."""
from pathlib import Path
import hashlib, subprocess, sys, os
base = Path(__file__).resolve().parent
env = dict(os.environ, BIGSURFACE_ROOT=str(base/'Big'),
           ZIG_LOCAL_CACHE_DIR=str(base/'cache/local'), ZIG_GLOBAL_CACHE_DIR=str(base/'cache/global'))
subprocess.run([sys.executable, base/'HID/Build.py'], check=True, cwd=base, env=env)
binary = base / 'HID/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver'
print('Test19',hashlib.sha256(binary.read_bytes()).hexdigest())
