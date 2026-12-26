"""Regression suite for local reference frames. Does not refresh originals."""
from pathlib import Path
import sys
import tempfile,subprocess,os
root=Path(__file__).resolve().parents[1]
os.chdir(root)
ids=[15242,16863,17016,17018,17020,17021,17023,17024,17025,17027,17028,17204,17865,
     19059,19065,19072,19077,19083,19088]
with tempfile.TemporaryDirectory(dir=root/'build') as temp:
    output=Path(temp)/'result.png'
    for n in ids:
        frame=root/f'debug/frame_{n:06}/frame.arf'
        reference=root/f'captures/hero-fixes/{n:06}.png'
        subprocess.run([sys.executable,'-B','studio/run.py','--package','games/hero','--replay',frame,output],check=True)
        if reference.read_bytes()!=output.read_bytes():
            raise SystemExit(f'changed frame {n}')
print('PASS 19 difficult frames')
