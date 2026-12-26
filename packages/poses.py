"""Join source identities to art slots. The runtime sees only validated rows."""
import struct


def encode_poses(data):
    entries=data['profile']['poses']
    art=data['sprites']
    if not 0 < len(entries) <= 512:
        raise ValueError("invalid pose count")
    result=bytearray(b'APS1')
    seen=set()
    for entry in entries:
        source=entry['source']
        channel=entry['channel']
        if type(source) is not int or not 1<=source<=65535 or type(channel) is not int or not 0<=channel<=3:
            raise ValueError("invalid source")
        if (channel,source) in seen:
            raise ValueError("ambiguous pose")
        seen.add((channel,source))
        pose=art[entry['id']]
        cell,phase,flip=pose['cell'],pose['phase'],pose['mirror']
        if type(cell) is not int or cell not in range(4) or type(phase) is not int or phase not in range(3) or type(flip) is not bool:
            raise ValueError("invalid atlas transform")
        result.extend(struct.pack('<HBBBB',source,channel,cell,phase,flip))
    return bytes(result)
