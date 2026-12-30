"""ROM-free round trips and rejection tests for both portable renderers."""
import hashlib
import json
import struct
from pathlib import Path
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from packages.portable import compile_package,read_package,matches,SLOTS

with tempfile.TemporaryDirectory() as name:
    root=Path(name)
    path=root/'test.a8rs'
    rom=root/'renamed.bin'
    rom.write_bytes(b'local fixture')
    digest=hashlib.sha256(rom.read_bytes()).hexdigest().encode()
    for game in ('hero',):
        source=Path('examples')/game
        blob=compile_package(source)
        assert blob==compile_package(source)
        path.write_bytes(blob)
        m,env=read_package(path,lambda data,suffix:hashlib.sha256(data).hexdigest())
        assert m['metadata']['author']=='Przemysław Króliszewski'
        assert m['metadata']['originalGame']['title']
        # Simulate the original v1 header without optional metadata.
        old=dict(m)
        old.pop('metadata')
        body=blob[12+int.from_bytes(blob[8:12],'little'):]
        def replace_header(header):
            data=json.dumps(header).encode()
            return blob[:8]+struct.pack('<I',len(data))+data+body
        path.write_bytes(replace_header(old))
        assert read_package(path)[0]==old
        path.write_bytes(blob)
        assert all('ARS_'+slot in env for slot in SLOTS[m['renderer']])
        assert all(env['ARS_'+f['slot']]==f['sha256'] for f in m['files'])
        assert not list(matches(root,[rom]))
        path.write_bytes(blob.replace(m['sha256'].encode(),digest,1))
        assert [p for p,_,_ in matches(root,[root])]==[rom]
        for bad in (replace_header(dict(old,metadata={'warps':{'bad':[[10,1],[10,2]]}})),
                    replace_header(dict(old,metadata={'warps':{'bad':[[32768,1]]}})),
                    replace_header(dict(old,metadata={'warps':{'bad':[[12,True]]}})),
                    replace_header(dict(old,metadata={'warps':{'bad':[[12,256]]}})),
                    replace_header(dict(old,metadata={'warps':{'bad':'script'}})),
                    replace_header(dict(old,metadata={'credits':'invalid'})),
                    replace_header(dict(old,metadata={'originalGame':{'year':True}})),
                    replace_header(dict(old,metadata={'author':'x'*513})),
                    replace_header(dict(old,metadata={'script':'ignored'})),blob[:8],blob[:4]+b'\x02'+blob[5:],blob[:8]+b'\xff'*4+blob[12:],
                    blob[:-1],blob+b'x',blob[:-1]+bytes([blob[-1]^1]),
                    blob.replace(b'"slot":"VIEW"',b'"slot":"../X"',1)):
            path.write_bytes(bad)
            try:
                read_package(path)
            except ValueError:
                continue
            raise AssertionError('accepted damaged package')
print('PASS portable packages')
