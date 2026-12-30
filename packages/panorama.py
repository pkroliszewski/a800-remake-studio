"""Compile a clipped, counter-driven backdrop. All coordinates are output pixels."""
import struct
from packages.environment import number
from packages.game import asset


def encode(base, spec, layers, budget):
    blob = bytearray()

    def put(*values):
        blob.extend(struct.pack('<%dI' % len(values), *(v & 0xffffffff for v in values)))

    def address(a):
        return number(a, 0, 49151)

    def byte(v):
        return number(v, 0, 255)

    x, y, w, h = spec['clip']
    put(number(x, 0, 1343), number(y, 0, 959),
        number(w, 1, 1344-x), number(h, 1, 960-y))
    before = number(spec['before'], 1, len(layers)-1)
    dark, flag = spec['dark']
    page, busy = spec['loading']
    put(before, address(dark), byte(flag), address(page), byte(busy),
        byte(spec['dim']), number(spec['key'], 0, 0xffffff))
    for group in ('still', 'moving'):
        checks = spec[group]
        put(number(len(checks), 1, 16))
        for a, v in checks:
            put(address(a), byte(v))
    coarse, fine, duration, rate = spec['timer']
    stage, pos, count, start, end = spec['finish']
    put(address(coarse), address(fine), number(duration, 1, 255), number(rate, 1, 255),
        address(stage), address(pos), number(count, 1, 254), byte(start), number(end, start+1, 255))
    split, total, fade = spec['timeline']
    hud, top, bottom, shade, dim = spec['shade']
    put(number(total, 2, 65535), number(split, 1, total-1), number(fade, 1, total),
        number(hud, 0, h), number(top, 0, h-1), number(bottom, top+1, h), byte(shade), byte(dim))
    planes = spec['planes']
    put(number(len(planes), 3, 12))
    light = spec.get('sunlight')
    if light:
        try:
            asset(base, light['file'])
        except FileNotFoundError:
            light = None
    if light:
        tiles = light['tiles']
        if len(tiles) != 4 or len(set(tiles)) != 4:
            raise ValueError('expected four distinct glint quadrants')
        for index in tiles:
            tile = layers[number(index, before, len(layers)-1)]
            if tile['kind'] != 'grid' or tile['size'] != [8, 8] or not tile.get('erase'):
                raise ValueError('expected masked 8x8 grid')
        planes = [*planes, dict(file=light['file'], x=0, y=light['y'], w=w, h=h,
                                travel=light['travel'], opacity=1, mirror=False)]
    for i, p in enumerate(planes):
        if light and i == len(planes)-1:
            put(number(light['before'], 1, len(planes)-2), address(light['flashRegister']),
                number(light['minimum'], 1, duration), number(light['ticksPerSecond'], 1, 255), *tiles)
        width, height = number(p['w'], 1, 4096), number(p['h'], 1, 4096)
        # A full-size opaque backdrop can share its original decoded image.
        if light and not p['mirror'] and p['opacity'] == 1:
            ref = next((j for j, layer in enumerate(layers)
                        if layer['kind'] == 'image' and layer['frames'] == [p['file']]
                        and [4*d for d in layer['size']] == [width, height]), None)
            if ref is not None:
                put(number(p['x'], -4096, 4096), number(p['y'], -4096, 4096),
                    width, height, number(p['travel'], -8192, 8192), 255, 0, 0, ref)
                continue
        budget -= width * height * 4
        if budget < 0:
            raise ValueError('decoded panorama budget exceeded')
        path = asset(base, p['file'])
        size = number(path.stat().st_size, 24, 8388608)
        png = path.read_bytes()
        if png[:8] != b'\x89PNG\r\n\x1a\n' or max(struct.unpack('>II', png[16:24])) > 4096:
            raise ValueError('invalid panorama PNG')
        sw, sh = struct.unpack('>II', png[16:24])
        if not sw or not sh or sw*sh > 4194304:
            raise ValueError('panorama image too large')
        put(number(p['x'], -4096, 4096), number(p['y'], -4096, 4096), width, height,
            number(p['travel'], -8192, 8192), number(round(255*p['opacity']), 0, 255),
            int(bool(p['mirror'])), size)
        blob.extend(png)
    return blob, bool(light)
