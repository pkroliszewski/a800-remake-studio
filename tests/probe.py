"""Test a clean Studio install with a generated cartridge, including removal."""
import sys,os,subprocess,tempfile,time,shlex,json,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
sys.path.insert(0,str(root))
from examples.probe.create import create
from packages.scene import encode_scene
from packages.game import identify,select

with tempfile.TemporaryDirectory(dir=root/'build') as name:
    t=Path(name)
    base=create(t)
    digest=identify(base)['sha256']
    assert select(t/'games',digest)==base
    blob=encode_scene(base)
    (t/'plan').write_bytes(blob)
    args=[sys.executable,'-B','studio/run.py','--games',t/'games','--rom',t/'probe.rom']
    env=dict(os.environ,ARS_WORK=name,HOME=name,ARS_SHOTS=',240,',SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    shot=t/'debug/frame_000240'
    def launch(extra):
        proc=subprocess.Popen([*args,*extra,'-nosound','-xl-rev','altirra','-basic-rev','altirra','-pal'],env=env)
        try:
            end=time.monotonic()+50
            while not (shot/'metadata.json').exists():
                if proc.poll()!=None or time.monotonic()>end:
                    raise RuntimeError('missing probe frame')
                time.sleep(.1)
        finally:
            if proc.poll()==None:
                proc.terminate()
                try: proc.wait(timeout=4)
                except subprocess.TimeoutExpired: proc.kill();proc.wait()
    subprocess.run([*args,'--check'],check=True)
    subprocess.run([sys.executable,'-B','studio/new.py','empty',t/'probe.rom','--cart-type','2','--games',t/'scratch'],check=True)
    subprocess.run([sys.executable,'-B','studio/run.py','--package',t/'scratch/empty','--check'],check=True)
    launch([])
    frame=shot/'frame.asr'
    subprocess.run([*args,'--replay',frame,t/'out.png'],check=True)
    assert (t/'out.png').read_bytes()==(shot/'enhanced.png').read_bytes()
    flags=shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','libpng'],text=True))
    subprocess.run(['cc','-I.','-Iadapters/atari800/antic2','tests/probe.c','renderer/layers.c',*flags,'-o',t/'check'],check=True)
    subprocess.run([t/'check',t/'plan',frame],check=True)
    dump=json.loads(subprocess.check_output([root/'build/inspect-frame',frame]))
    assert len(dump['cells'])==6 and dump['cells']['1536']==7 and dump['samples'][1]['value']==7
    profile=json.loads((base/'scene.json').read_text())
    profile['observations']['cell']['address']+=1
    (base/'scene.json').write_text(json.dumps(profile))
    assert subprocess.run([*args,'--replay',frame,t/'wrong.png']).returncode!=0
    assert not (t/'wrong.png').exists()
    shot.rename(t/'enhanced')
    base.rename(t/'uninstalled')
    assert select(t/'games',digest)==None
    launch(['-cart-type','2'])
    assert not (shot/'frame.asr').exists()
    assert (shot/'original.png').read_bytes()==(t/'enhanced/original.png').read_bytes()
    print('PASS native without packages, identical original, scene replay')

with tempfile.TemporaryDirectory(dir=root/'build') as name:
    target=Path(name)/'autotile'
    subprocess.run(['cc','-I.','-Iadapters/atari800/antic2','tests/autotile.c',
                    'renderer/layers.c',*flags,'-o',target],check=True)
    subprocess.run([target],check=True)
