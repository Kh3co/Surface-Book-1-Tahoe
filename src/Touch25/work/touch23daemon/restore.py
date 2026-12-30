# Offline input: original IPTSDaemon.zip v1.4, renamed IPTSDaemon-release.zip.
from pathlib import Path
import hashlib
import sys
import subprocess
import zipfile

here = Path(__file__).resolve().parent
archive = here / 'IPTSDaemon-release.zip'
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
if digest(archive) != '8e439b56604f8b6c616511960f7afdcd9e2f20679f3804faaae102bef70868d6':
    raise SystemExit('Unexpected upstream v1.4 release digest')
with zipfile.ZipFile(archive) as z:
    for name in ['IPTSDaemon','libfmt.9.dylib','libinih.0.dylib','presets/surface-book-1.conf']:
        source = 'IPTSDaemon/IPTSDaemon/' + name
        out = here / 'origin' / source
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(z.read(source))
for step in ['prepare.py','verify.py']:
    subprocess.run([sys.executable, '-B', step], cwd=here, check=True)
if digest(here / 'private.tgz') != '9aad2df9619a75244a8f24c30f428668f6dd7e988157d508b9464b9f3418851a':
    raise SystemExit('Unexpected private.tgz digest')
