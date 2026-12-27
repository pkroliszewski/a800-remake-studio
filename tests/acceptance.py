"""Public acceptance plus optional private regression in a clean, disposable tree."""
from pathlib import Path
import hashlib,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='studio-accept-') as name:
    clean=Path(name)
    for folder in ('core','adapters','examples','renderer','packages','studio','tests','vendor'):
        shutil.copytree(root/folder,clean/folder,ignore=shutil.ignore_patterns('__pycache__','*.o'))
    shutil.copyfile(root/'test.sh',clean/'test.sh')
    def run(*cmd):
        subprocess.run(cmd,cwd=clean,check=True)
    def python(*args):
        run(sys.executable,'-B',*args)
    def fingerprints():
        return {f:hashlib.sha256((clean/'build'/f).read_bytes()).hexdigest()
                for f in ('atari800','replay','inspect-frame')}
    run('bash','test.sh')
    python('adapters/atari800/bootstrap.py')
    original=fingerprints()
    python('studio/run.py','--package','examples/hero','--check')
    print('PASS H.E.R.O. artwork package without a cartridge',flush=True)
    python('studio/run.py','--package','examples/montezuma','--check')
    print('PASS Montezuma artwork package without a cartridge',flush=True)
    python('tests/probe.py')
    # SDL2 keycodes for Keyboard 1 on the first port of a clean install.
    config=(clean/'build/.atari800.cfg').read_text().splitlines()
    for setting in ('PORT_0_MODE=1', '0_UP=1073741906', '0_DOWN=1073741905',
                    '0_LEFT=1073741904', '0_RIGHT=1073741903', '0_TRIGGER=32'):
        assert 'SDL2_JOY_'+setting in config, setting
    print('PASS default joystick on arrow keys and Space',flush=True)
    if '--hero' in sys.argv:
        shutil.copytree(root/'games/hero',clean/'games/hero')
        (clean/'private').mkdir()
        for f in ('game.rom','atari.cfg'):
            shutil.copyfile(root/'private'/f,clean/'private'/f)
        for folder in ('standard','lit','hero-fixes'):
            shutil.copytree(root/'captures'/folder,clean/'captures'/folder)
        (clean/'debug').symlink_to(root/'debug',target_is_directory=True)
        python('studio/run.py','--check')
        for script in ('replay','difficult','mutations'):
            python('tests/'+script+'.py')
        python('tests/live.py',*(['--long'] if '--long' in sys.argv else []))
        python('tests/live.py','--bump')
    if original!=fingerprints():
        raise RuntimeError('executables changed')
    print('PASS clean install and unchanged executables')
