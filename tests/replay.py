"""Re-render all local samples and reject a damaged capture."""
from pathlib import Path
import sys
import subprocess
import tempfile
import os

root=Path(__file__).resolve().parents[1]
os.chdir(root)
samples=sorted(Path('captures').glob('*/frame_*/frame.arf'))
if not samples:
    raise SystemExit('Run tests/live.py first')
with tempfile.TemporaryDirectory(dir='build') as d:
    result=Path(d)/'result.png'
    for f in samples:
        subprocess.run([sys.executable,'-B','studio/run.py','--package','games/hero','--replay',f,result],check=True)
        if result.read_bytes()!=f.with_name('enhanced.png').read_bytes():
            raise SystemExit('Replay mismatch '+str(f))
    bad=Path(d)/'bad.arf'
    bad.write_bytes(samples[0].read_bytes()[:64])
    bad_result=Path(d)/'bad.png'
    proc=subprocess.run([sys.executable,'-B','studio/run.py','--package','games/hero','--replay',bad,bad_result],capture_output=True)
    assert proc.returncode and not bad_result.exists() and b'incomplete capture' in proc.stderr
    print('PASS',len(samples),'replays and truncated frame rejection')
