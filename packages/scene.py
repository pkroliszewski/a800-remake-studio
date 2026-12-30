"""Compile ordered layers with named RAM/CPU predicates and embedded PNG frames."""
import struct
from packages.environment import number
from packages.game import asset,read

def words(*v):
    return struct.pack('<%dI'%len(v),*v)

def autotile(layer):
    variants=layer['variants']
    corners=layer.get('corners',{})
    masks=[''.join(d for i,d in enumerate('NESW') if m&(1<<i)) or 'core' for m in range(16)]
    turns=['NE','ES','SW','WN']
    if 'core' not in variants or set(variants)-set(masks) or set(corners)-set(turns):
        raise ValueError('invalid edge or corner names')
    frames=list(dict.fromkeys([*variants.values(),*corners.values()]))
    table=[frames.index(variants.get(m,variants['core'])) for m in masks]
    table+=[frames.index(corners[t]) if t in corners else 255 for t in turns]
    ledges=bytearray(256)
    for code in layer.get('ledges',[]):
        ledges[number(code,0,255)]=1
    colors=layer.get('keys',[])
    number(len(colors),0,16)
    return frames,bytes(table)+ledges+words(len(colors),*(number(c,0,0xffffff) for c in colors))

def encode_scene(base):
    data=read(base,'scene.json')
    if set(data)-{'observations','layers','capture','transition','panorama'}:
        raise ValueError('expected observations and layers')
    obs=data['observations']
    number(len(obs),0,64)
    layers=data['layers']
    number(len(layers),0,256)
    if not isinstance(obs,dict) or not isinstance(layers,list):
        raise ValueError('bad scene structure')
    capture=data.get('capture',[])
    number(len(capture),0,64)
    blob=bytearray(b'ASC1'+words(len(obs),len(layers),len(capture)))
    if 'transition' in data:
        t=data['transition']
        if not isinstance(t,dict) or set(t)!={'watch','threshold','quiet','out','in','limit','areas'}:
            raise ValueError('invalid transition settings')
        start,length=t['watch']
        number(start,0,49151)
        number(length,1,49152-start)
        areas=t['areas']
        number(len(areas),1,4)
        blob[:4]=b'ASC2'
        blob+=words(start,length,number(t['threshold'],1,length),number(t['quiet'],1,30),
                    number(t['out'],1,60),number(t['in'],1,60),
                    number(t['limit'],t['out'],120),len(areas))
        for x,y,w,h in areas:
            number(x,0,335)
            number(y,0,239)
            blob+=words(x,y,number(w,1,336-x),number(h,1,240-y))
    atlas='panorama' in data or any(l.get('kind')=='pm_atlas' for l in layers)
    erase=atlas or any('erase' in l for l in layers)
    materials=erase or any('materials' in l for l in layers)
    use_probe=materials or any('probe' in l for l in layers)
    if materials or any('repeat' in l for l in layers):
        blob[:4]=b'ASC7' if atlas else b'ASC6' if erase else b'ASC5' if materials else b'ASC4' if use_probe else b'ASC3'
        blob[12:12]=words(int('transition' in data))
    for start,length in capture:
        blob+=words(number(start,0,49151),number(length,1,49152-start))
    for spec in obs.values():
        if spec['kind']=='ram.u8' and set(spec)=={'kind','address'}:
            blob+=words(0,number(spec['address'],0,49151))
        elif spec['kind']=='sta.abs_x' and set(spec)=={'kind','pc'}:
            blob+=words(1,number(spec['pc'],0,65535))
        else:
            raise ValueError('unsupported observation')
    cost=decoded=0
    for layer in layers:
        kind=['image','grid','pm','autotile','pm_atlas'].index(layer['kind'])
        keys={'kind','offset','size','frames','when','period','key','position'}
        grid={'address','shape','stride','code','mask'}
        keys.update([set(),grid,{'channel','bits','replace','background'},grid|{'ledges','variants','corners','keys'},set()][kind])
        if kind==4:
            kind=6
            keys={'kind','channels','size','sheet','count','limit','background','poses',
                  'period','offset','when'}
        if kind==1 and 'repeat' in layer:
            keys.update({'repeat','replace','background','probe'})
            keys.remove('key')
        if kind in (0,1,3) and 'repeat' not in layer:
            keys.add('materials')
        if kind==1 and 'repeat' not in layer:
            keys.add('erase')
        if kind==3:
            keys-={'period','frames','key'}
        if set(layer)-keys:
            raise ValueError(f'unknown layer keys {set(layer)-keys}')
        w,h=layer['size']
        number(w,1,336)
        number(h,1,240)
        x,y=layer.get('offset',[0,0])
        number(x,-336,335)
        number(y,-240,239)
        pos=[list(obs).index(name)+1 if name is not None else 0 for name in layer.get('position',[None,None])]
        if len(pos)!=2:
            raise ValueError('position needs x,y references')
        a=stride=code=mask=0
        cols=rows=1
        bits=b''
        if kind in (1,3):
            cols,rows=layer['shape']
            number(cols,1,336//w)
            number(rows,1,240//h)
            stride=number(layer.get('stride',cols),cols,49152)
            a=number(layer['address'],0,49152-(rows-1)*stride-cols)
            mask=number(layer.get('mask',255),1,255)
            code=number(layer['code'],0,255)
            if code&~mask:
                raise ValueError('masked code cannot match')
        nx=ny=1
        if kind==1 and 'repeat' in layer:
            nx,ny=layer['repeat']
            number(nx,1,336//w)
            number(ny,1,240//h)
            kind=5
            bits=words(nx,ny)
        if kind==6:
            nx=number(layer['count'],1,64)
            stride=number(layer['limit'],1,128)
            channels=layer['channels']
            if not isinstance(channels,list) or not channels or len(channels)>8:
                raise ValueError('invalid atlas channels')
            for channel in channels:
                flag=1<<number(channel,0,7)
                if a&flag:
                    raise ValueError('duplicate atlas channel')
                a|=flag
            poses=layer['poses']
            if not isinstance(poses,list) or w>64 or h>64:
                raise ValueError('invalid atlas dimensions or poses')
            code=number(len(poses),1,32)
            mask=int('period' in layer)
            bits=words(nx)
            seen=set()
            area=0
            for pose in poses:
                if set(pose)-{'size','bits','frame','mirror'}:
                    raise ValueError('invalid atlas pose')
                pw,ph=pose['size']
                number(pw,1,32)
                number(ph,1,32)
                area=max(area,pw*ph)
                frame=number(pose.get('frame',0),0,nx-1)
                mirror=pose.get('mirror',False)
                raw=bytes.fromhex(pose['bits'])
                if (type(mirror)!=bool or len(raw)!=(pw*ph+7)//8 or not any(raw)
                        or raw[-1]&((1<<(-pw*ph%8))-1) or (pw,ph,raw) in seen):
                    raise ValueError('invalid or duplicate atlas mask')
                seen.add((pw,ph,raw))
                bits+=words(pw,ph,frame,int(mirror))+raw
            cost+=stride*(area+w*h)
        if kind==2:
            a=number(layer['channel'],0,7)
            bits=bytes.fromhex(layer['bits'])
            if w>64 or h>64 or len(bits)!=(w*h+7)//8:
                raise ValueError('invalid P/M dimensions or mask')
            if 'replace' in layer or 'background' in layer:
                if 'key' in layer:
                    raise ValueError('incompatible PM key')
                kind=4
        if kind in (4,5):
            inks=layer['replace']
            number(len(inks),1,16)
            bg=number(layer['background'],0,0xffffff)
            if bg in inks:
                raise ValueError('background in replacement palette')
            bits+=words(bg,len(inks),*(number(c,0,0xffffff) for c in inks))
        when=layer.get('when',{})
        number(len(when),0,64)
        if kind==6:
            frames=[layer['sheet']]
        elif kind==3:
            frames,bits=autotile(layer)
        else:
            frames=layer['frames']
        number(len(frames),1,64)
        if use_probe and kind==5:
            if 'probe' not in layer:
                bits+=words(0)
            else:
                probe=layer['probe']
                if not isinstance(probe,dict) or set(probe)!={'code','row','color','columns'}:
                    raise ValueError('invalid grid probe')
                points=probe['columns']
                if not isinstance(points,list) or len(points) not in (1,len(frames)):
                    raise ValueError('probe needs one column or one per frame')
                if len(set(points))!=len(points):
                    raise ValueError('duplicate probe column')
                bits+=words(len(points),number(probe['code'],0,255),number(probe['row'],0,h-1),
                            number(probe['color'],0,0xffffff),*(number(v,0,w-1) for v in points))
        frame_count=len(frames)
        if materials and kind in (0,1,3):
            config=layer.get('materials')
            if 'materials' not in layer:
                bits+=words(0)
            else:
                required={'sample','sets'} | ({'source'} if kind==0 else set())
                if not isinstance(config,dict) or set(config)!=required:
                    raise ValueError('invalid materials')
                u,v=config['sample']
                sets=config['sets']
                number(len(sets),1,16)
                sw,sh=w,h
                if kind==0:
                    a=number(config['source'],0,len(layers)-1)
                    source=layers[a]
                    if source['kind'] not in ('grid','autotile') or 'position' in source:
                        raise ValueError('material source needs a fixed grid')
                    sw,sh=source['size']
                bits+=words(len(sets),number(u,0,sw-1),number(v,0,sh-1))
                colors=set()
                names=list(frames)
                for color,folder in sets:
                    number(color,0,0xffffff)
                    if color in colors or not isinstance(folder,str) or not folder:
                        raise ValueError('invalid material selector')
                    colors.add(color)
                    bits+=words(color)
                    names.extend(folder+'/'+f.rsplit('/',1)[-1] for f in frames)
                frames=names
        if erase and kind==1:
            pairs=layer.get('erase',[])
            if not isinstance(pairs,list) or ('erase' in layer and ('key' in layer or 'materials' in layer)):
                raise ValueError('erase needs an unfiltered grid')
            bits+=words(number(len(pairs),int('erase' in layer),16))
            inks=set()
            backgrounds=set()
            for pair in pairs:
                if not isinstance(pair,list) or len(pair)!=2:
                    raise ValueError('expected ink and background')
                src,dst=(number(v,0,0xffffff) for v in pair)
                if src in inks or src in backgrounds or dst in inks or src==dst:
                    raise ValueError('ambiguous grid erase palette')
                inks.add(src)
                backgrounds.add(dst)
                bits+=words(src,dst)
        passes=128 if kind in (2,4) else 1
        if kind==3:
            passes+=len(layer.get('corners',{}))
        if kind!=6:
            cost+=cols*rows*w*h*passes
        decoded+=w*h*nx*ny*64*len(frames)
        if decoded>67108864:
            raise ValueError('decoded sprite budget exceeded')
        if cost>4000000:
            raise ValueError('layer budget exceeded')
        key=number(layer.get('key',0x1000000),0,0x1000000)
        if kind==6:
            key=number(layer['background'],0,0xffffff)
        blob+=words(kind,x&0xffffffff,y&0xffffffff,w,h,*pos,a,cols,rows,stride,code,mask,
                    key,number(layer.get('period',1),1,65535),len(when),frame_count)
        for name,value in when.items():
            low,high=value if isinstance(value,list) else [value,value]
            blob+=words(list(obs).index(name),number(low,0,255),number(high,low,255))
        blob+=bits
        for name in frames:
            path=asset(base,name)
            size=number(path.stat().st_size,24,8388608)
            png=path.read_bytes()
            if png[:8]!=b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',png[16:24])!=(4*w*nx,4*h*ny):
                raise ValueError('expected 4x PNG: '+name)
            blob+=words(size)+png
            if len(blob)>67108864:
                raise ValueError('scene too large')
    if 'panorama' in data:
        from packages.panorama import encode
        extra,lit=encode(base,data['panorama'],layers,67108864-decoded)
        blob[:4]=b'ASC9' if lit else b'ASC8'
        blob+=extra
        if len(blob)>67108864:
            raise ValueError('scene too large')
    return bytes(blob)
