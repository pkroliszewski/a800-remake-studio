"""Select a local game package by verified cartridge digest."""
from pathlib import Path
import sys,os,hashlib,tempfile,argparse
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
from packages.game import identify,select,bands

def cache(blob,suffix):
    (root/'build').mkdir(exist_ok=True)
    dest=root/'build'/(hashlib.sha256(blob).hexdigest()+suffix)
    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as tmp:
        tmp.write(blob)
    os.replace(tmp.name,dest)
    return str(dest)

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
    base=args.package
    digest=None
    if not base or not (args.check or args.replay):
        rom=args.rom.resolve(strict=True)
        digest=hashlib.sha256(rom.read_bytes()).hexdigest()
        if not base and not args.native:
            base=select(args.games,digest)
    if not base and not args.native:
        if args.replay or args.check:
            raise ValueError('no matching package')
        print('No matching package. Native raster.',flush=True)
        args.native=True
    env={k:v for k,v in os.environ.items() if not k.startswith('ARS_') or k in ('ARS_WORK','ARS_SHOTS')}
    opts=[]
    if not args.native:
        base=base.resolve()
        m=identify(base)
        if digest and m['sha256']!=digest:
            raise ValueError('wrong cartridge')
        print('ARS',m['id'],m['renderer'],flush=True)
        if m['renderer']=='scene4':
            from packages.scene import encode_scene
            env['ARS_SCENE']=cache(encode_scene(base),'.asc')
            if args.check:
                os.execve(root/'build/replay',['replay','--validate'],env)
            if args.replay:
                run=[root/'build/replay','scene',*(p.resolve() for p in args.replay)]
                os.execve(run[0],run,env)
            if not args.check:
                env['ARS_CART']=str(rom)
        elif m['renderer']=='bands4':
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
    os.chdir(env.get('ARS_WORK',root))
    config=Path.cwd()/'test.cfg' if 'ARS_WORK' in env else root/'private/atari.cfg'
    run=[root/'build/atari800',*(['-config',config] if config.exists() else []),
         '-windowed','-xl','-antic2','-antic2-scale','4',*opts,'-cart',rom,*extra]
    os.execve(run[0],run,env)

if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,TypeError,KeyError) as error:
        raise SystemExit(f'Studio: {error}')
