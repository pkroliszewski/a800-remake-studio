"""Exercise profile substitutions against a real frame without changing user files."""
from pathlib import Path
import tempfile
import json
import os
import copy
import subprocess
import sys
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
from packages.compile import compile_plan, gains
from packages.environment import compile_field
from packages.poses import encode_poses

profile=json.loads((root/'games/hero/profile.json').read_text())
src=root/'captures/standard/frame_000102'
env=json.loads((root/'games/hero/environment.json').read_text())
def render(data,swap=False,field=env):
    with tempfile.TemporaryDirectory(dir=root/'build') as d:
        path=Path(d)
        from packages.game import bands,identify
        base=root/'games/hero'
        def cache(blob,suffix):
            dest=path/('compiled'+suffix)
            dest.write_bytes(blob)
            return str(dest)
        settings,art=bands(base,identify(base),cache,data,field,swap)
        subprocess.run([root/'build/replay',settings['ARS_PLAN'],src/'frame.arf',path/'out.png',*art],
                       env=dict(os.environ,**settings),check=True)
        return (path/'out.png').read_bytes()

base=render(profile)
assert base==(src/'enhanced.png').read_bytes()
assert render(profile,True)!=base
other=copy.deepcopy(profile)
other['profile']['rules'][0]['emit']='gallery.deep'
assert render(other)==render(profile,True)
pose=copy.deepcopy(profile)
pose['sprites']['rescuer.right.flight.1']['cell']=1
assert render(pose)!=base
pose['profile']['poses'].append(pose['profile']['poses'][0])
try:
    encode_poses(pose)
except ValueError:
    pass
else:
    raise AssertionError('duplicate pose')
print('PASS independent backdrop, rule, pose and duplicate-source rejection')

variant=copy.deepcopy(env)
variant['materials']['stone']['ambient']=0
assert render(profile,field=variant)!=base
print('PASS independent material')
