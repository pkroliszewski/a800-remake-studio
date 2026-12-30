"""A8RS v1. Deterministic, path-free bundles of precompiled runtime data."""
import hashlib
import json
from pathlib import Path
import re
import struct
from packages.game import bands,identify,readiness,check_warps
from packages.scene import encode_scene

MAGIC=b'A8RS\x01\x00\x00\x00'
LIMIT=128*1024*1024
SLOTS={'scene4':['SCENE'],'bands4':['PLAN','FIELD','STYLE','POSES','PATTERNS','ATLAS',
                                  'TEXTURE','BARRIER','SECONDARY','GALLERY','DEEP']}

def check_metadata(meta):
    if not isinstance(meta,dict) or set(meta)-{'author','version','homepage','artworkLicense','credits','originalGame','warps'}:
        raise ValueError('invalid package metadata')
    check_warps(meta.get('warps',{}))
    def string(value):
        if not isinstance(value,str) or not value.strip() or not value.isprintable() or len(value)>512:
            raise ValueError('invalid metadata text')
    for key in ('author','version','homepage','artworkLicense'):
        if key in meta:
            string(meta[key])
    credits=meta.get('credits',[])
    if not isinstance(credits,list) or len(credits)>32:
        raise ValueError('invalid credits')
    for credit in credits:
        string(credit)
    game=meta.get('originalGame',{})
    if not isinstance(game,dict) or set(game)-{'title','publisher','year'}:
        raise ValueError('invalid original game')
    for key in ('title','publisher'):
        if key in game:
            string(game[key])
    if 'year' in game and (type(game['year'])!=int or not 1<=game['year']<=9999):
        raise ValueError('invalid year')

def check(m):
    if not isinstance(m,dict) or set(m)-{'metadata'}!={'id','title','renderer','sha256','cartType','gains','files'}:
        raise ValueError('invalid A8RS manifest')
    check_metadata(m.get('metadata',{}))
    if not isinstance(m['id'],str) or not re.fullmatch('[a-z0-9][a-z0-9._-]{0,63}',m['id']):
        raise ValueError('invalid ID')
    if not isinstance(m['title'],str) or not m['title'].strip() or not m['title'].isprintable() or len(m['title'])>96:
        raise ValueError('invalid title')
    if not isinstance(m['sha256'],str) or not re.fullmatch('[0-9a-f]{64}',m['sha256']):
        raise ValueError('invalid cartridge digest')
    if type(m['cartType'])!=int or not 1<=m['cartType']<=255:
        raise ValueError('invalid cartridge type')
    r=m['renderer']
    if not isinstance(r,str) or r not in SLOTS:
        raise ValueError('unknown renderer')
    gains=m['gains']
    if not isinstance(gains,list) or len(gains)!=(2 if r=='bands4' else 0) or any(type(v)!=int or not 0<=v<=256 for v in gains):
        raise ValueError('invalid gains')
    if not isinstance(m['files'],list):
        raise ValueError('invalid file list')
    keys=[]
    for f in m['files']:
        if not isinstance(f,dict) or set(f)!={'slot','size','sha256'} or type(f['size'])!=int or not 0<f['size']<=LIMIT or not isinstance(f['sha256'],str) or not re.fullmatch('[0-9a-f]{64}',f['sha256']):
            raise ValueError('invalid record')
        keys.append(f['slot'])
    if keys not in (SLOTS[r],SLOTS[r]+['VIEW']):
        raise ValueError('unknown, missing or unordered slots')

def compile_package(base,title=None):
    raw=identify(base)
    m={k:raw[k] for k in ('id','renderer','sha256','cartType')}
    m.update(title=title or raw.get('title',m['id']),gains=[],files=[])
    if 'metadata' in raw:
        m['metadata']=raw['metadata']
    payload={}
    if m['renderer']=='scene4':
        payload['SCENE']=encode_scene(base)
    elif m['renderer']=='bands4':
        env,images=bands(base,raw,lambda blob,suffix:bytes(blob))
        m['gains']=[int(env['ARS_GAIN_'+k]) for k in 'AB']
        env.update(ARS_GALLERY=images[0],ARS_DEEP=images[1])
        for slot in SLOTS['bands4']:
            blob=env['ARS_'+slot]
            payload[slot]=blob if isinstance(blob,bytes) else Path(blob).read_bytes()
    else:
        raise ValueError('unknown renderer')
    view=readiness(raw)
    if view:
        payload['VIEW']=view
    for slot,blob in payload.items():
        m['files'].append(dict(slot=slot,size=len(blob),sha256=hashlib.sha256(blob).hexdigest()))
    check(m)
    header=json.dumps(m,sort_keys=True,separators=(',',':'),ensure_ascii=False).encode()
    if len(header)>16384:
        raise ValueError("manifest exceeds 16 KiB")
    data=MAGIC+struct.pack('<I',len(header))+header+b''.join(payload.values())
    if len(data)>LIMIT:
        raise ValueError('package exceeds 128 MiB')
    return data

def read_package(path,cache=None,metadata=False):
    if path.stat().st_size>LIMIT:
        raise ValueError('package exceeds 128 MiB')
    with path.open('rb') as f:
        prefix=f.read(12)
        if len(prefix)!=12 or prefix[:8]!=MAGIC:
            raise ValueError('unsupported A8RS version')
        size=int.from_bytes(prefix[8:],'little')
        if not 0<size<=16384:
            raise ValueError('invalid manifest length')
        m=json.loads(f.read(size).decode('utf-8'))
        check(m)
        if path.stat().st_size!=12+size+sum(v['size'] for v in m['files']):
            raise ValueError('wrong package length')
        if metadata:
            return m
        env={'ARS_GAIN_'+k:str(v) for k,v in zip('AB',m['gains'])}
        for entry in m['files']:
            data=f.read(entry['size'])
            if len(data)!=entry['size'] or hashlib.sha256(data).hexdigest()!=entry['sha256']:
                raise ValueError('damaged '+entry['slot'])
            if cache:
                env['ARS_'+entry['slot']]=cache(data,'.bin')
        return m,env

def catalog(folder):
    for path in sorted(folder.glob('*.a8rs')):
        yield path,read_package(path,metadata=True)
    for path in sorted(folder.glob('*/manifest.json')):
        yield path.parent,identify(path.parent)

def matches(folder,roots):
    index={}
    for path,m in catalog(folder):
        index.setdefault(m['sha256'],[]).append((path,m))
    for root in roots:
        for rom in sorted(root.rglob('*')) if root.is_dir() else [root]:
            if rom.is_symlink() or not rom.is_file() or rom.stat().st_size>32*1024*1024:
                continue
            digest=hashlib.sha256(rom.read_bytes()).hexdigest()
            for path,m in index.get(digest,[]):
                yield rom,path,m
