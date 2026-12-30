"""Compile, inspect and match portable A800 Remake Studio packages."""
import argparse,sys,tempfile,os
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from packages.portable import compile_package,read_package,matches

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest='command',required=True)
    pack=sub.add_parser('build')
    pack.add_argument('source',type=Path)
    pack.add_argument('output',type=Path)
    pack.add_argument('--title')
    check=sub.add_parser('inspect')
    check.add_argument('package',type=Path)
    scan=sub.add_parser('scan')
    scan.add_argument('folder',type=Path)
    scan.add_argument('paths',nargs='+',type=Path)
    args=parser.parse_args()
    if args.command=='scan':
        found=False
        for rom,path,m in matches(args.folder,args.paths):
            found=True
            print(f"{m.get('title',m['id'])}\t{path}\t{rom}")
        if not found:
            print('No compatible cartridge found.')
        return
    if args.command=='build':
        dest=args.output
        if dest.suffix!='.a8rs':
            parser.error('expected an .a8rs output')
        data=compile_package(args.source.resolve(),args.title)
        dest.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as tmp:
            tmp.write(data)
        os.replace(tmp.name,dest)
    else:
        dest=args.package
    m,_=read_package(dest)
    if args.command=='inspect' and 'metadata' in m:
        import json
        print(json.dumps(m['metadata'],ensure_ascii=False,indent=2))
    print(m['title'],m['renderer'],m['sha256'],dest)

if __name__=='__main__':
    try:
        main()
    except (ValueError,TypeError,KeyError,OSError) as exc:
        raise SystemExit(f'Studio: {exc}')
