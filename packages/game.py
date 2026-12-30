"""Data-only game packages. Each path is interpreted relative to its package."""
import hashlib
import json
import re
import struct
from pathlib import Path
from packages.environment import number,compile_field
from packages.compile import compile_plan,gains
from packages.poses import encode_poses

def asset(base,name):
    path=(base/name).resolve(strict=True)
    if base.resolve() not in path.parents or not path.is_file():
        raise ValueError(f'not a package file: {name}')
    return path

def read(base,name):
    return json.loads(asset(base,name).read_text())

def readiness(manifest):
    """Compile bounded, read-only live presentation evidence separately from replay."""
    if 'readiness' not in manifest:
        return None
    policy=manifest['readiness']
    if not isinstance(policy,dict) or set(policy)-{'checks','room','minPatterns'}:
        raise ValueError('invalid readiness policy')
    checks=policy.get('checks')
    if not isinstance(checks,list) or not 1<=len(checks)<=16:
        raise ValueError('expected 1..16 readiness checks')
    room=number(policy['room'],0,49151) if 'room' in policy else 65535
    patterns=number(policy.get('minPatterns',0),0,128)
    result=struct.pack('<4sHBB',b'ARV1',room,patterns,len(checks))
    seen=set()
    for check in checks:
        if not isinstance(check,list) or len(check)!=3:
            raise ValueError('expected [address, minimum, maximum]')
        addr=number(check[0],0,49151)
        if addr in seen:
            raise ValueError('duplicate readiness address')
        seen.add(addr)
        lo=number(check[1],0,255)
        result+=struct.pack('<HBB',addr,lo,number(check[2],lo,255))
    return result

def check_warps(warps):
    """Manual debugger presets only. No scripts, expressions or callbacks."""
    if not isinstance(warps,dict) or len(warps)>16:
        raise ValueError('invalid warps')
    for name,pairs in warps.items():
        if not re.fullmatch('[a-z][a-z0-9_-]{0,23}',name) or not isinstance(pairs,list) or not 1<=len(pairs)<=16:
            raise ValueError('invalid warp')
        seen=set()
        for pair in pairs:
            if not isinstance(pair,list) or len(pair)!=2 or any(type(n)!=int for n in pair):
                raise ValueError('invalid warp pair')
            addr,value=pair
            if addr in seen or not 0<=addr<32768 or not 0<=value<=255:
                raise ValueError('invalid warp byte')
            seen.add(addr)

def identify(base):
    m=read(base,'manifest.json')
    if m['format']!='ARS1' or not re.fullmatch('[a-z0-9._-]+',m['id']) or not re.fullmatch('[0-9a-f]{64}',m['sha256']):
        raise ValueError('invalid ARS1 identity')
    number(m['cartType'],1,255)
    check_warps(m.get("metadata",{}).get("warps",{}))
    readiness(m)
    return m

def select(folder,digest):
    found=[p.parent for p in sorted(folder.glob('*/manifest.json'))
           if identify(p.parent)['sha256']==digest]
    if len(found)>1:
        raise ValueError('ambiguous SHA-256 match')
    return found[0] if found else None

def style(m):
    lo,hi=m['viewport']
    number(lo,0,239)
    number(hi,lo+1,240)
    inks=m['inks']
    if len(inks)!=8 or any(len(row)!=3 for row in inks) or len(m['beam'])!=2:
        raise ValueError('invalid color ramps')
    a,b=m['barriers']
    for row in [a,b]:
        w,h,n,k,e,c=row
        number(w,1,24)
        number(h,w,24)
        number(n,1,960)
        number(k,n,960)
        number(e,0,40)
        number(c,0,40)
    if b[0]!=b[1] or b[5]!=0:
        raise ValueError('slab needs fixed width and zero center threshold')
    header=struct.pack('<41I',lo,hi,*(number(v,0,0xffffff) for row in inks for v in row),
                       *map(number,m['beam']),number(m['neutral']),*a,*b)

    channel,w,h=m['lineTrack']
    line=struct.pack('<3I',number(channel,0,7),number(w,1,64),number(h,1,64))
    first,second=m['tracks']
    if first['channel']==second['channel']:
        raise ValueError('track conflict')
    return header+line+track(first)+track(second)

def track(t):
    w,z=t['width']
    h,k=t['height']
    number(w,1,64)
    number(z,w,64)
    number(h,1,64)
    number(k,h,64)
    values=[number(t['channel'],0,7),w,z,h,k]
    if len(t['ranges'])!=4:
        raise ValueError('four ink ranges required')
    for start,end in t['ranges']:
        values.extend([number(start,0,63),number(end,start+1,64)])
    edge=['centroid','edge'].index(t['mode'])
    values.extend([edge,number(t['origin'],1,72)])
    if edge:
        width,left,right,row,other=t['phaseProbe']
        values.extend([number(width,w,z),number(left,0,width-1),number(right,0,width-1),
                       number(row,0,h-1),number(other,0,h-1)])
    else:
        start,end=t['directionRows']
        a,b=t['phases']
        values.extend([number(t['anchorRow'],0,h-1),number(start,0,h-1),number(end,start+1,h),
                       number(a,1,z),number(b,a+1,z)])
    table=[0]*130
    for start,end,cell,rows in t['poses']:
        for height in range(number(start,h,k),number(end,start,k)+1):
            if table[2*height+1]:
                raise ValueError('ambiguous height')
            table[2*height:2*height+2]=[number(cell,0,4),number(rows,1,104)]
    return struct.pack('<150I',*values,*table)

def patterns(m,path):
    r=m['observation']
    if r['kind']!='sta.abs_x.descending' or r['page']%256:
        raise ValueError('unsupported CPU observation')
    header=struct.pack('<5I',number(r['pc'],1,65535),number(r['zp'],0,254),
                       number(r['page'],0,65280),number(r['length'],1,64),number(r['channel'],0,3))
    blob=path.read_bytes()
    if blob[:4]!=b'A2P2' or len(blob)<28:
        raise ValueError('expected A2P2')
    return blob[:8]+header+blob[28:]

def bands(base,m,cache,profile=None,field=None,swap=False):
    data=profile if profile is not None else read(base,'profile.json')
    if any(data['manifest'][k]!=m[k] for k in ('id','sha256')):
        raise ValueError('profile identity mismatch')
    art=base/'art'
    if art.is_symlink():
        raise ValueError('external artwork directory')
    files={k:asset(art,m['assets'][k]) for k in ['texture','barrier','secondary','patterns']}
    sheets=m['assets']['atlas']
    atlas=bytearray(struct.pack('<I',number(len(sheets),1,32)))
    seen=set()
    for name in sheets:
        file=asset(art,name)
        size=number(file.stat().st_size,24,8388608)
        png=file.read_bytes()
        shape=struct.unpack('>II',png[16:24])
        if shape in seen or shape[1]%24 or shape[0]>256 or shape[1]>6144:
            raise ValueError('invalid pose atlas')
        seen.add(shape)
        atlas+=struct.pack('<I',size)+png
    slots=[data['art'][k] for k in data['manifest']['slots']]
    if swap:
        slots.reverse()
    env=gains(slots)
    env.update(ARS_ATLAS=cache(atlas,".atlas"),ARS_PLAN=cache(compile_plan(data),'.arp'),
        ARS_FIELD=cache(compile_field(field if field is not None else read(base,'environment.json')),'.env1'),
        ARS_STYLE=cache(style(m),'.sty'),ARS_POSES=cache(encode_poses(data),'.aps'),
        ARS_PATTERNS=cache(patterns(m,files['patterns']),'.a2p'))
    for k in ['texture','barrier','secondary']:
        env['ARS_'+k.upper()]=str(files[k])
    return env,[str(asset(art,a['file'])) for a in slots]
