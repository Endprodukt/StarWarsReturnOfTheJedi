"""extract_atst_walk.py - the AT-ST walk cycle from a Maya rig into src/atst_walk.h

    py -3.10 tools/extract_atst_walk.py "F:/_ref/atst/animworks/Star_Wars_AT_ST_Rig/scenes/AT_ST_Walking_Animation.mb" src/atst_walk.h

Reads the scene's animation curves (Maya 2015 binary, IFF FOR8) without Maya:
the 60-frame (30 fps) cycle of the foot controls, the toes and the body. The
rig walks on a treadmill (ctl_SRT moves back as the body moves on), so a foot
relative to the body is its control's Z less the SRT's travel. Only the motion
is kept; draw_walker keeps our own ESB-style legs. Everything is scaled by the
track width (rig feet at x +-387, ours at +-0.96) and re-phased so that index 0
is the left foot landing and index 30 the right one (draw_walker's ph = k*pi).
"""
import struct
import sys

GROUPS = (b'FOR8', b'LIS8', b'CAT8', b'PROP')
def chunks(b, p, end):
    while p + 16 <= end:
        tag = b[p:p+4]; size, = struct.unpack('>Q', b[p+8:p+16]); d = p + 16
        if tag in GROUPS:
            yield tag, b[d:d+4], d + 4, d + size
        else:
            yield tag, None, d, d + size
        p = d + size if tag in GROUPS else d + ((size + 7) & ~7)
def nodes(b):
    """(type tag, name, parent, [(chunk tag, data)]) for every node created"""
    out = []
    def walk(p, end):
        for tag, ft, d, e in chunks(b, p, end):
            if ft is not None:
                if tag == b'FOR8' and ft not in (b'Maya', b'HEAD', b'FINF'):
                    items = [(t, b[dd:ee]) for t, f2, dd, ee in chunks(b, d, e)]
                    name = parent = None
                    for t, data in items:
                        if t == b'CREA':
                            parts = data[1:].split(b'\0'); name = parts[0].decode('latin1')
                            parent = parts[1].decode('latin1') if len(parts) > 1 and parts[1] else None
                    out.append((ft.decode('latin1'), name, parent, items))
                else:
                    walk(d, e)
    walk(0, len(b))
    return out

def curve(items):
    """keys [(frame, value, in_slope, out_slope)] at 30 fps (6000 ticks/s), pre, post"""
    import struct as st
    ktv = []; ix = iy = ox = oy = None; pre = pst = 0
    for t, d in items:
        if t == b'CMPD' and d.startswith(b'ktv['):
            z = d.index(b'\0') + 2
            n = (len(d) - z) // 12
            for k in range(n):
                tk, v = st.unpack('>id', d[z + 12*k: z + 12*k + 12]); ktv.append((tk / 200.0, v))
        if t == b'DBLE':
            nm = d[:d.index(b'\0')]
            z = d.index(b'\0') + 2
            vals = [st.unpack('>d', d[z+8*k:z+8*k+8])[0] for k in range((len(d)-z)//8)]
            if nm.startswith(b'kix'): ix = vals
            elif nm.startswith(b'kiy'): iy = vals
            elif nm.startswith(b'kox'): ox = vals
            elif nm.startswith(b'koy'): oy = vals
            elif nm == b'pre': pre = vals[0]
            elif nm == b'pst': pst = vals[0]
    keys = []
    for k, (f, v) in enumerate(ktv):
        si = iy[k] / ix[k] if ix and k < len(ix) and abs(ix[k]) > 1e-12 else None   # value per second
        so = oy[k] / ox[k] if ox and k < len(ox) and abs(ox[k]) > 1e-12 else None
        keys.append((f, v, si, so))
    return keys, pre, pst


def ev(keys, f):
    """value of a curve at frame f (Hermite; missing tangents clamped auto)"""
    if f <= keys[0][0]:
        return keys[0][1]
    if f >= keys[-1][0]:
        return keys[-1][1]
    def slope(i):
        t, v, si, so = keys[i]
        if so is not None:
            return so / 30.0                      # value per second -> per frame
        if i == 0 or i == len(keys) - 1:
            return 0.0
        pv, nv = keys[i - 1][1], keys[i + 1][1]
        if (v - pv) * (nv - v) <= 0:              # an extremum or a hold: flat
            return 0.0
        return (nv - pv) / (keys[i + 1][0] - keys[i - 1][0])
    for i in range(len(keys) - 1):
        t0, v0 = keys[i][0], keys[i][1]
        t1, v1 = keys[i + 1][0], keys[i + 1][1]
        if t0 <= f <= t1:
            h = t1 - t0; u = (f - t0) / h
            m0, m1 = slope(i) * h, slope(i + 1) * h
            if keys[i + 1][2] is not None:
                m1 = keys[i + 1][2] / 30.0 * h
            return ((2*u**3 - 3*u**2 + 1) * v0 + (u**3 - 2*u**2 + u) * m0 +
                    (-2*u**3 + 3*u**2) * v1 + (u**3 - u**2) * m1)


def main():
    src, out = sys.argv[1], sys.argv[2]
    b = open(src, 'rb').read()
    cur = {n[1]: curve(n[3])[0] for n in nodes(b) if n[0] in ('PCTU', 'PCTA', 'PCTL')}
    K = 0.96 / 387.3                              # rig units -> ours, by the track width
    srt = lambda f: ev(cur['ctl_SRT_translateZ'], f)          # 0 .. -1497 over the cycle
    rows = []
    for i in range(60):
        f = 1 + (23 + i) % 60                     # index 0: the left foot lands (frame 24)
        r = {}
        for side, key in (('l', 'LF'), ('r', 'RT')):
            r[side + 'z'] = (ev(cur[f'ctl_Foot_{key}_translateZ'], f) + srt(f))
            r[side + 'y'] = max(0.0, ev(cur[f'ctl_Foot_{key}_translateY'], f) * K)   # no dip below ground
            r[side + 't'] = ev(cur[f'ctl_Toe_{key}_rotateX'], f)
        r['bob'] = ev(cur['ctl_body_translateY'], f)
        r['sway'] = -ev(cur['ctl_body_translateZ'], f) * K   # body local Z is world -X
        r['roll'] = ev(cur['ctl_body_rotateX'], f)
        r['pitch'] = ev(cur['ctl_body_rotateZ'], f)
        rows.append(r)
    for side in 'lr':                             # the feet about their mean, ours
        m = sum(r[side + 'z'] for r in rows) / 60
        for r in rows:
            r[side + 'z'] = (r[side + 'z'] - m) * K
    lo = min(r['bob'] for r in rows)
    for r in rows:
        r['bob'] = (r['bob'] - lo) * K
    with open(out, 'w', newline='\n') as o:
        o.write('/* atst_walk.h - generated by tools/extract_atst_walk.py, do not edit.\n'
                ' * The AT-ST walk cycle (60 steps, index 0: left foot lands, 30: right):\n'
                ' * per foot its place along the course (z), its lift (y) and toe dip (t, rad)\n'
                ' * relative to the body; the body\'s bob (up from its lowest), sideways sway,\n'
                ' * roll and pitch (rad). Motion from the "Star Wars AT-ST Rig" walk scene\n'
                ' * (Animworks), scaled to our walker by the track width. */\n'
                'static const struct { float lz, ly, lt, rz, ry, rt, bob, sway, roll, pitch; } ATST_WALK[60] = {\n')
        for r in rows:
            o.write('    { ' + ', '.join(f"{r[k]:7.3f}f" for k in ('lz', 'ly', 'lt', 'rz', 'ry', 'rt', 'bob', 'sway', 'roll', 'pitch')) + ' },\n')
        o.write('};\n')
    print('stride %.2f..%.2f lift %.2f bob %.2f sway %.2f..%.2f' % (
        min(r['lz'] for r in rows), max(r['lz'] for r in rows), max(r['ly'] for r in rows),
        max(r['bob'] for r in rows), min(r['sway'] for r in rows), max(r['sway'] for r in rows)))


if __name__ == '__main__':
    main()
