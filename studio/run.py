"""Select a local game package by verified cartridge digest."""
from pathlib import Path
import json,sys,os,hashlib,tempfile,argparse
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
from packages.game import identify,bands,readiness
from packages.portable import catalog,read_package

def cache(blob,suffix):
    (root/'build').mkdir(exist_ok=True)
    dest=root/'build'/(hashlib.sha256(blob).hexdigest()+suffix)
    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as tmp:
        tmp.write(blob)
    os.replace(tmp.name,dest)
    return str(dest)

def load_preferences(env,folder):
    """Keep independent menu choices across games and Studio checkouts."""
    try:
        folder.mkdir(parents=True,exist_ok=True,mode=0o700)
    except OSError as error:
        print(f'Studio: preferences unavailable: {error}',file=sys.stderr)
        return '-windowed'
    def selected(name,value):
        path=folder/name
        env['ARS_PREF_'+name.upper()]=str(path)
        try:
            with path.open('rb') as f:
                return f.read(32).strip()==value
        except FileNotFoundError:
            return False
        except OSError as error:
            print(f'Studio: cannot read {name}: {error}',file=sys.stderr)
            return False
    if selected('overlays',b'on'):
        env['ARS_RECORD_UI']='1'
    if selected('display',b'8bit'):
        env['ARS_START_8BIT']='1'
    return '-fullscreen' if selected('fullscreen',b'on') else '-windowed'

def emulator_config(env,extra,base):
    """Use one profile for interactive launches. Keep test and custom configs separate."""
    if '-config' in extra:
        return []
    legacy=base/'private/atari.cfg'
    if 'ARS_WORK' in env:
        legacy=Path(env['ARS_WORK']).resolve()/'test.cfg'
    elif 'ARS_PREF_DISPLAY' in env:
        config=Path(env['ARS_PREF_DISPLAY']).with_name('atari800.cfg')
        env['ARS_STUDIO_PROFILE']='1'
        if config.exists():
            return ['-config',config]
        # Import the old portable settings once without modifying the source.
        for source in (legacy,base/'build/.atari800.cfg'):
            if source.is_file():
                data=source.read_bytes()
                try:
                    with config.open('xb') as f:
                        f.write(data)
                except FileExistsError:
                    pass
                break
        return ['-config',config,'-autosave-config']
    return ['-config',legacy] if legacy.is_file() else []

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--games',type=Path,default=root/'games')
    parser.add_argument('--rom',type=Path,default=root/'private/game.rom')
    parser.add_argument('--package',type=Path)
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--native',action='store_true')
    parser.add_argument('--replay',nargs=2,type=Path)
    args,extra=parser.parse_known_args()
    if args.check and args.replay:
        raise ValueError('choose either validation or replay')
    if args.package and args.native:
        raise ValueError('choose package or native')
    if any(v in ('-cart','-cart2','-run','-antic2-pack','-antic2-art') for v in extra):
        raise ValueError('use --rom and a package to select the cartridge')
    interactive=not (args.native or args.check or args.replay or
                     os.getenv('SDL_VIDEODRIVER') in ('dummy','offscreen') or
                     any(x in extra for x in ('-antic2-test','-antic2-toggle-test')))
    base=args.package
    digest=None
    if not base or not (args.check or args.replay):
        rom=args.rom.resolve(strict=True)
        digest=hashlib.sha256(rom.read_bytes()).hexdigest()
        if not base and not args.native:
            found=[p for p,m in catalog(args.games) if m['sha256']==digest]
            if len(found)>1:
                raise ValueError('ambiguous SHA-256 match')
            base=found[0] if found else None
    if not base and not args.native:
        if args.replay or args.check:
            raise ValueError('no matching package')
        print('No matching package. Native raster.',flush=True)
        args.native=True
    env={k:v for k,v in os.environ.items() if not k.startswith('ARS_') or k in ('ARS_WORK','ARS_SHOTS')}
    opts=[]
    if not args.native:
        base=base.resolve()
        portable=base.is_file()
        if portable:
            m,settings=read_package(base,cache)
            env.update(settings)
        else:
            m=identify(base)
        if digest and m['sha256']!=digest:
            raise ValueError('wrong cartridge')
        print('ARS',m['id'],m['renderer'],flush=True)
        if m['renderer']=='scene4':
            from packages.scene import encode_scene
            if not portable:
                env['ARS_SCENE']=cache(encode_scene(base),'.asc')
            if args.check:
                os.execve(root/'build/replay',['replay','--validate'],env)
            if args.replay:
                run=[root/'build/replay','scene',*(p.resolve() for p in args.replay)]
                os.execve(run[0],run,env)
            if not args.check:
                env['ARS_CART']=str(rom)
        elif m['renderer']=='bands4':
            if portable:
                images=[env['ARS_GALLERY'],env['ARS_DEEP']]
            else:
                settings,images=bands(base,m,cache)
                env.update(settings)
            if args.check:
                run=[root/'build/replay',env['ARS_PLAN'],'--validate','unused',*images]
                os.execve(run[0],run,env)
            if args.replay:
                run=[root/'build/replay',env['ARS_PLAN'],*(p.resolve() for p in args.replay),*images]
                os.execve(run[0],run,env)
            if not args.check:
                opts=['-antic2-art',env['ARS_FIELD'],env['ARS_TEXTURE'],rom,
                      '-antic2-mine',env['ARS_BARRIER'],env['ARS_ATLAS'],
                      '-antic2-gallery',images[0],'-antic2-deep',images[1],
                      '-antic2-miner',env['ARS_SECONDARY'],'-antic2-pack',env['ARS_PATTERNS'],rom]
        else:
            raise ValueError('unknown renderer')
        if args.check:
            return
        opts=['-cart-type',str(m['cartType']),*opts]
    elif args.replay or args.check:
        raise ValueError('native mode requires a live cartridge')
    window='-windowed'
    if interactive:
        parent=Path.home()/('Library/Application Support' if sys.platform=='darwin' else '.config')
        window=load_preferences(env,parent/'A800 Remake Studio')
        states=parent/'A800 Remake Studio'/'states'/digest
        states.mkdir(parents=True,exist_ok=True,mode=0o700)
        env['ARS_STATES']=str(states)
        env['ARS_WARPS']=json.dumps(m.get('metadata',{}).get('warps',{}),separators=(',',':'))
        env['ARS_RECORDINGS']=str(root/'recordings')
        env['ARS_ROM_NAME']=args.rom.name
        env['ARS_LOGO']=str(root/'docs/assets/on-dark.png')
        # Both packages and the native side of the wipe share a 336x240 canvas.
        # Atari800's default NTSC TV crop is only 224 lines.
        if not args.native:
            opts.extend(['-horiz-area','336','-vert-area','240'])
        policy=readiness(m) if not args.native else None
        if policy:
            env['ARS_VIEW']=cache(policy,'.arv')
    config=emulator_config(env,extra,root)
    os.chdir(env.get('ARS_WORK',root))
    run=[root/'build/atari800',*config,
         window,'-xl','-antic2','-antic2-scale','4',*opts,'-cart',rom,*extra]
    os.execve(run[0],run,env)

if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,TypeError,KeyError) as error:
        raise SystemExit(f'Studio: {error}')
