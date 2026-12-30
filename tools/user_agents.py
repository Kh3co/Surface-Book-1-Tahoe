"""Render launch agent plists into a new local directory. No registration or privileged changes."""
from pathlib import Path
import argparse,plistlib
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("output",type=Path)
a=p.parse_args()
src=Path(__file__).resolve().parents[1]/"macOS"/"Home"/"Library"/"LaunchAgents"
files=list(src.glob("*.plist.template"))
if len(files)!=2:raise SystemExit("Missing launch agent templates")
a.output.mkdir(parents=True,exist_ok=False)
for f in files:
    d=plistlib.loads(f.read_bytes())
    for k in ("ProgramArguments","StandardOutPath"):
        if k not in d:continue
        if isinstance(d[k],list):d[k]=[v.replace("@HOME@",str(Path.home())) for v in d[k]]
        else:d[k]=d[k].replace("@HOME@",str(Path.home()))
    (a.output/f.stem).write_bytes(plistlib.dumps(d,sort_keys=False))

