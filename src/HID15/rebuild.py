import os,sys,subprocess
from pathlib import Path
base=Path(__file__).resolve().parent
os.environ['BIGSURFACE_ROOT']=str(base/'Big')
for folder in ['Input','Big','HID']:
 subprocess.run([sys.executable,base/folder/'Build.py'],check=True)
