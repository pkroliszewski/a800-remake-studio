from pathlib import Path
import tempfile,sys,json,shutil
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from packages.game import identify,select,readiness
from packages.scene import encode_scene
from examples.probe.create import create

def reject(fn):
    try:
        fn()
    except (ValueError,KeyError):
        return
    raise AssertionError('bad input accepted')

with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    pkg=create(folder)
    digest=identify(pkg)['sha256']
    assert select(folder/'games','0'*64)==None
    shutil.copytree(pkg,folder/'games/duplicate')
    reject(lambda:select(folder/'games',digest))
    p=pkg/'scene.json'
    original=p.read_text()
    for i,k,v in [(0,'address',49151),(0,'shape',[0,1]),(0,'mask',1),(0,'when',{'foo':1}),
                  (1,'position',['unknown',None]),(1,'period',0),(1,'size',[7,8]),
                  (2,'bits','ab'),(2,'channel',8),(2,'eval','pass')]:
        scene=json.loads(original)
        scene['layers'][i][k]=v
        p.write_text(json.dumps(scene))
        reject(lambda:encode_scene(pkg))
    grid=json.loads(original)
    for pairs in ([],[[1,1]],[[1,2],[1,3]],[[1,2],[2,3]],[[5]],[[1,-1]]):
        grid['layers'][0]['erase']=pairs
        p.write_text(json.dumps(grid))
        reject(lambda:encode_scene(pkg))
    grid['layers'][0]['erase']=[[1,2],[3,4]]
    p.write_text(json.dumps(grid))
    assert encode_scene(pkg)[:4]==b'ASC6'
    pose=dict(size=[1,1],bits='80')
    atlas=dict(kind='pm_atlas',channels=[0,1],sheet='teal.png',size=[8,8],
               limit=2,count=1,background=0,poses=[pose])
    p.write_text(json.dumps(dict(observations={},layers=[atlas])))
    assert encode_scene(pkg)[:4]==b'ASC7'
    for k,v in [('channels',[1,1]),('limit',0),('count',2),('poses',[pose,pose]),
                ('poses',[dict(pose,frame=1)]),('poses',[dict(pose,bits='81')])]:
        p.write_text(json.dumps(dict(observations={},layers=[dict(atlas,**{k:v})])))
        reject(lambda:encode_scene(pkg))
    # 3.2M samples without overlays, 6.4M with a single corner per tile.
    tile=dict(kind='autotile',address=1536,code=7,shape=[40,25],size=[8,8],
              variants={'core':'teal.png'})
    budget=dict(observations={},layers=[tile]*50)
    p.write_text(json.dumps(budget))
    encode_scene(pkg)
    tile['corners']={'NE':'teal.png'}
    p.write_text(json.dumps(budget))
    reject(lambda:encode_scene(pkg))
    p.write_text(original)
    (pkg/'teal.png').rename(folder/'external.png')
    (pkg/'teal.png').symlink_to(folder/'external.png')
    reject(lambda:encode_scene(pkg))
print('PASS duplicate identities, scope, grid, predicates, PNG dimensions, P/M and invalid keys')

for value in (None, {}, {'checks':[]}, {'checks':[[49152,0,1]]},
              {'checks':[[0,2,1]]}, {'checks':[[0,1,1]]*2},
              {'checks':[[0,0,0]],'minPatterns':129},
              {'checks':[[0,1,2]],'room':True}):
    reject(lambda:readiness({'readiness':value}))
assert readiness({}) is None
print('PASS readiness bounds and legacy packages')

from studio.run import load_preferences
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)/'A800 Remake Studio'
    env={}
    assert load_preferences(env,folder)=='-windowed' and 'ARS_START_8BIT' not in env
    assert 'ARS_RECORD_UI' not in env
    Path(env['ARS_PREF_OVERLAYS']).write_text('on')
    Path(env['ARS_PREF_FULLSCREEN']).write_text('on')
    Path(env['ARS_PREF_DISPLAY']).write_text('8bit')
    saved={}
    assert load_preferences(saved,folder)=='-fullscreen' and saved['ARS_START_8BIT']=='1'
    assert saved['ARS_RECORD_UI']=='1'
    Path(saved['ARS_PREF_OVERLAYS']).write_text('off')
    Path(saved['ARS_PREF_DISPLAY']).write_text('Enhanced')
    restored={}
    assert load_preferences(restored,folder)=='-fullscreen' and 'ARS_START_8BIT' not in restored
    assert 'ARS_RECORD_UI' not in restored
    Path(saved['ARS_PREF_FULLSCREEN']).write_text('invalid')
    assert load_preferences({},folder)=='-windowed'
print('PASS per-user display preferences and fallback')

from studio.run import emulator_config
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    env={}
    folder=base/'profile'
    load_preferences(env,folder)
    cfg=folder/'atari800.cfg'
    assert emulator_config(env,[],base)==['-config',cfg,'-autosave-config']
    legacy=base/'build/.atari800.cfg'
    legacy.parent.mkdir()
    legacy.write_bytes(b'Atari800\nSDL2_JOY_0_TRIGGER=120\nSOUND_RATE=48000\n')
    assert emulator_config(env,[],base)==['-config',cfg,'-autosave-config']
    assert cfg.read_bytes()==legacy.read_bytes()
    cfg.write_text('Atari800\nSOUND_RATE=44100\n')
    assert emulator_config(env,[],base)==['-config',cfg]
    assert '44100' in cfg.read_text() and '48000' in legacy.read_text()
    assert emulator_config(env,['-config','custom.cfg'],base)==[]
    assert emulator_config({},[],base)==[]
    assert emulator_config(dict(env,ARS_WORK=work),[],base)==[]
print('PASS shared emulator profile, migration, overrides and test isolation')
