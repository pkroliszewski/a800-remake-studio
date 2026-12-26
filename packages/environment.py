"""Compile a material library and horizontal regions into unsigned LE words."""
import struct

def number(n,low=0,high=0xffffffff):
    if type(n)!=int or not low<=n<=high:
        raise ValueError(f'expected integer {low}..{high}, got {n!r}')
    return n

def encode_region(region,materials,width,height):
    start,end=region['rows']
    number(start,0,height-1)
    number(end,start+1,height)
    material=materials[region['material']]
    low,high=material['coverage']
    number(low,1,64)
    number(high,low,64)
    palette=region['palette']
    if not 1<=len(palette)<=16:
        raise ValueError('expected 1..16 colours')
    area=(end-start)*width
    words=[start,end,number(region['lightSource'],0,1),
           number(material['knownMin'],1,area),number(material['majorityMin'],1,area),
           low,high,number(material['cluster'],1,area),
           number(material['ambient'],0,255),number(material['floorBoost'],0,255),
           number(material['limit'],1,512),len(palette),*map(number,palette)]
    return struct.pack('<28I',*words,*([0]*(28-len(words))))

def compile_environment(data):
    width,height=data['size']
    number(width,1,4096)
    number(height,1,4096)
    regions=data['regions']
    n=number(len(regions),1,256)
    blob=struct.pack('<4s4I',b'ENV1',width,height,n,number(data['flashPercent'],0,100))
    last=0
    for region in regions:
        blob+=encode_region(region,data['materials'],width,height)
        if region['rows'][0]<last:
            raise ValueError('overlapping or unordered regions')
        last=region['rows'][1]
    return blob

def compile_field(data):
    # Three-band adapter for the existing 336x240 art atlas.
    env=compile_environment(data)
    if data['size']!=[336,240] or len(data['regions'])!=3:
        raise ValueError('field requires three regions at 336x240')
    for region in data['regions']:
        a,b=region['rows']
        if b-a!=40 or a%2:
            raise ValueError('expected 40 rows on even scanline')
    f=data['field']
    def points(rows,limits):
        if any(len(row)!=len(limits) for row in rows):
            raise ValueError('invalid coordinates')
        return [number(v,0,m) for row in rows for v,m in zip(row,limits)]
    if [len(f[k]) for k in ('modes','anchors','rectangles','objects')]!=[240,2,4,4]:
        raise ValueError('invalid field shape')
    return env+struct.pack('<267I',number(f['blank']),*(number(v,0,255) for v in f['modes']),
        *points(f['anchors'],[335,239,0xffffffff]),*points(f['rectangles'],[336,240,336,240]),
        *points([f['objects']],[7,0xffffffff,240,336]))

if __name__=='__main__':
    import json,sys
    from pathlib import Path
    if len(sys.argv)!=3:
        raise SystemExit('environment.py input.json output.env1')
    data=json.loads(Path(sys.argv[1]).read_text())
    blob=compile_field(data) if 'field' in data else compile_environment(data)
    Path(sys.argv[2]).write_bytes(blob)
