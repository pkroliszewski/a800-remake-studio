"""Clean SDL2 build for Apple Silicon. No game files needed."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os, shlex, subprocess, sys, tempfile

if len(sys.argv)!=1:
    raise SystemExit("Run without arguments. No prototype import required.")
root=Path(__file__).resolve().parents[2]
os.chdir(root)
vendor=Path('vendor/atari800')
adapter=Path('adapters/atari800')
build=Path('build')
build.mkdir(exist_ok=True)
cc=os.getenv('CC','cc')
def pkg(option):
    return shlex.split(subprocess.check_output(['pkg-config',option,'sdl2','libpng'],text=True))
flags=['-std=c99','-O2','-DHAVE_CONFIG_H','-DNETSIO','-I.','-I'+str(vendor),
       '-I'+str(adapter),'-I'+str(adapter/'antic2'),'-I/opt/homebrew/include/lame','-I/opt/homebrew/include',*pkg('--cflags')]
common=['core/scene.c','renderer/layers.c']
sources=[str((adapter if p.startswith('antic2/') else vendor)/p)
         for p in (vendor/'sources.txt').read_text().splitlines()]
sources.extend(str(adapter/name) for name in ('movie.m','studio_ui.m'))
with tempfile.TemporaryDirectory(dir=build) as temp:
    def compile_one(src):
        obj=str(Path(temp)/(src.replace('/','_')+'.o'))
        objc=['-fobjc-arc','-fblocks'] if src.endswith('.m') else []
        subprocess.run([cc,*flags,*objc,'-c',src,'-o',obj],check=True)
        return obj
    with ThreadPoolExecutor(6) as pool:
        objects=dict(zip(sources+common,pool.map(compile_one,sources+common)))
    def link(name,objs,libs):
        target=Path(temp)/name
        subprocess.run([cc,*objs,'-o',target,*libs],check=True)
    link('replay',[compile_one('studio/replay.c'),objects[str(adapter/'antic2/renderer.c')],
                   *(objects[k] for k in common)],shlex.split(subprocess.check_output(
                       ['pkg-config','--libs','libpng'],text=True)))
    link('atari800',objects.values(),['-L/opt/homebrew/lib','-lreadline','-ltermcap',
        '-lmp3lame','-lpthread','-lm','-lz',*pkg('--libs'),'-framework','Cocoa',
        '-framework','CoreText','-framework','CoreGraphics','-framework','AVFoundation',
        '-framework','CoreMedia','-framework','CoreVideo','-framework','AudioToolbox'])
    link('inspect-frame',[compile_one('studio/inspect.c')],[])
    for name in ['replay','atari800','inspect-frame']:
        os.replace(Path(temp)/name,build/name)
print('Studio build OK')
