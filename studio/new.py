"""Start an empty, passthrough scene4 package without copying the cartridge."""
import argparse,hashlib,json,re
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument('id')
parser.add_argument('rom',type=Path)
parser.add_argument('--cart-type',required=True,type=int,choices=range(1,256),metavar='N')
parser.add_argument('--games',type=Path,default=Path('games'))
args=parser.parse_args()
if not re.fullmatch('[a-z0-9][a-z0-9._-]{0,62}',args.id):
    parser.error('expected lowercase package id')
digest=hashlib.sha256(args.rom.read_bytes()).hexdigest()
dest=args.games/args.id
dest.mkdir(parents=True,exist_ok=False)
(dest/'art').mkdir()
for name,data in [('scene',dict(observations={},layers=[])),
                  ('manifest',dict(format='ARS1',id=args.id,sha256=digest,renderer='scene4',cartType=args.cart_type))]:
    (dest/(name+'.json')).write_text(json.dumps(data,indent=2)+'\n')
print(dest)
