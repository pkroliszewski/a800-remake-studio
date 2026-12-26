"""Exercise the local bridge and compare live/replayed images losslessly."""
from pathlib import Path
import os
import subprocess
import sys
import time
import tempfile
import shutil

root=Path(__file__).resolve().parents[1]
os.chdir(root)
frames=[102,2250,2600,2800,2900,3177,3500,3800] if '--long' in sys.argv else [102]
env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',
         ARS_SHOTS=','+','.join(map(str,frames))+',')
with tempfile.TemporaryDirectory(dir=root/'build') as temp:
    tmp=Path(temp)
    shutil.copyfile('private/atari.cfg',tmp/'test.cfg')
    env.update(ARS_WORK=str(tmp),HOME=str(tmp))
    args=[sys.executable,'-B','studio/run.py','-nosound','-xl-rev','altirra','-basic-rev','altirra','-pal']
    if '--bump' in sys.argv:
        args.append('-antic2-bump')
    with subprocess.Popen(args,env=env) as process:
        try:
            deadline=time.monotonic()+150
            for n in frames:
                path=tmp/'debug'/f'frame_{n:06}'
                while not (path/'metadata.json').exists():
                    if process.poll() is not None or time.monotonic()>deadline:
                        raise RuntimeError(f'missing capture {n}')
                    time.sleep(.1)
                result=tmp/'offline.png'
                subprocess.run([sys.executable,'-B','studio/run.py','--package','games/hero','--replay',path/'frame.arf',result],check=True)
                if (path/'enhanced.png').read_bytes()!=result.read_bytes():
                    raise RuntimeError(f'frame {n} differs')
                target=root/'captures'/('lit' if '--bump' in sys.argv else 'standard')/path.name
                target.mkdir(parents=True,exist_ok=True)
                for name in ['enhanced.png','original.png','frame.arf']:
                    shutil.copyfile(path/name,target/name)
                print('PASS live == replay',n,flush=True)
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)
