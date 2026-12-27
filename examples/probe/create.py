"""Generate an original 16 KiB test cartridge and a data-only scene4 pack."""
import hashlib,json,sys,zlib,struct
from pathlib import Path

def png(color):
    def chunk(tag,body):
        return struct.pack('>I',len(body))+tag+body+struct.pack('>I',zlib.crc32(tag+body))
    header=struct.pack('>IIBBBBB',32,32,8,6,0,0,0)
    rows=b''.join(b'\0'+bytes(color)*32 for _ in range(32))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b'')

def create(folder):
    base=folder/'games/probe'
    base.mkdir(parents=True,exist_ok=True)
    rom=bytearray(16384)
    # $8000 LDX #0 / LDA #7 / STA $0600,X / JMP $8000 / RTS (init)
    rom[:11]=bytes.fromhex('a2 00 a9 07 9d 00 06 4c 00 80 60')
    rom[-6:]=bytes.fromhex('00 80 00 04 0a 80')
    (folder/'probe.rom').write_bytes(rom)
    manifest=dict(format='ARS1',id='synthetic.probe',renderer='scene4',cartType=2,readiness={'checks':[[1536,7,7]]},
                  sha256=hashlib.sha256(rom).hexdigest())
    (base/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    for name,color in [('teal',(0,190,170,255)),('amber',(255,178,0,255)),('pink',(255,0,155,255))]:
        (base/(name+'.png')).write_bytes(png(color))
    data=dict(capture=[[1538,4]],observations={'cell':dict(kind='ram.u8',address=1536),'last':dict(kind='sta.abs_x',pc=32772)},
              layers=[
                dict(kind='grid',address=1536,code=7,shape=[2,1],size=[8,8],offset=[20,20],
                     frames=['teal.png'],when={'last':7}),
                dict(kind='image',size=[8,8],offset=[17,24],position=['cell',None],
                     frames=['amber.png','pink.png'],period=1,when={'cell':[7,8]}),
                dict(kind='pm',size=[8,8],channel=0,bits='ff'*8,frames=['pink.png'])])
    (base/'scene.json').write_text(json.dumps(data,indent=2)+'\n')
    return base

if __name__=='__main__':
    create(Path(sys.argv[1]))
