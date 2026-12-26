"""Profile mutations must work without recompiling the runtime."""
import copy
import json
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from packages.compile import compile_plan

profile=json.loads(Path("examples/synthetic/example.json").read_text())
plan=compile_plan(profile)
assert plan[6:]==bytes([1]+[2]*255)
for address in (0, 34, 2047, 2048, -1, True):
    p=copy.deepcopy(profile)
    p['profile']['observations'][0]['address']=address
    try:
        raw=compile_plan(p)
    except ValueError:
        assert type(address) is not int or address<0 or address>=2048
    else:
        assert type(address) is int and 0<=address<2048
        assert raw[6:]==plan[6:] and int.from_bytes(raw[4:6],"little")==address
profile['profile']['rules'][1]['when']['room']['min']=0
try:
    compile_plan(profile)
except ValueError:
    pass
else:
    raise AssertionError("ambiguous rule accepted")
print("PASS profile relocation, limits and ambiguous rule rejection")

from packages.environment import compile_environment
env=json.loads(Path('examples/synthetic/environment.json').read_text())
for section,key,value in [(env['regions'][1],'rows',[0,4]),(env['regions'][0],'palette',[]),
                          (env['materials']['ice'],'coverage',[55,20]),(env,'flashPercent',101)]:
    old=section[key]
    section[key]=value
    try:
        compile_environment(env)
    except ValueError:
        pass
    else:
        raise AssertionError(key)
    section[key]=old
print('PASS invalid region, palette, coverage and flash rejection')
