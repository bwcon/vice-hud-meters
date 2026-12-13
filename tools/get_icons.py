"""Makes the marker icons of HUD Meters from your own copy of the game.

The game draws its level icons as small vector movies in hud.gfx. This script reads that one file and draws still
pictures of them as PNG files. The repository and the zip contain no picture of the game: run this on your own computer.

  python get_icons.py hud.gfx OUTPUT_FOLDER          the icons that the mod uses
  python get_icons.py hud.gfx OUTPUT_FOLDER --all    every frame of both symbols, as a contact sheet

It needs Python 3.8 or later, and Microsoft Edge or Chrome to turn the vector shapes into pictures.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

SIZE = 64  # both symbols are drawn in a box of 64 units
# Picture name: (symbol, frame of the symbol, frame of the animation inside it)
# The game's own code gives the order: TemperamentComp has the faces 0, 2, 3, 4 for the four levels and 5 to 7 for the two
# warnings and Irredeemable, and RelationshipComp has the hearts 3 to 6 for the levels 0 to 3.
ICONS = {
    'profile-0': ('TemperamentComp', 10, 1),       # Psychopathic
    'profile-1': ('TemperamentComp', 7, 1),        # Ruthless
    'profile-2': ('TemperamentComp', 8, 1),        # Hardened
    'profile-3': ('TemperamentComp', 9, 1),        # Professional
    'profile-warning-1': ('TemperamentComp', 18, 51),
    'profile-warning-2': ('TemperamentComp', 19, 55),
    'profile-warning-3': ('TemperamentComp', 20, 168),  # Irredeemable
    'relationship-0': ('RelationshipComp', 7, 1),  # Running on Empty
    'relationship-1': ('RelationshipComp', 8, 1),  # Partners in Crime
    'relationship-2': ('RelationshipComp', 9, 1),  # Crazy in Love
    'relationship-3': ('RelationshipComp', 10, 1),  # Hot Together
}
PIXELS = 64


class Bits:
    def __init__(self, data, pos):
        self.d, self.p, self.b = data, pos, 0

    def ub(self, n):
        v = 0
        for _ in range(n):
            v = v << 1 | (self.d[self.p] >> (7 - self.b)) & 1
            self.b += 1
            if self.b == 8:
                self.b, self.p = 0, self.p + 1
        return v

    def sb(self, n):
        v = self.ub(n)
        return v - (1 << n) if n and v >> (n - 1) else v

    def align(self):
        if self.b:
            self.b, self.p = 0, self.p + 1

    def u8(self):
        self.align()
        self.p += 1
        return self.d[self.p - 1]

    def u16(self):
        self.align()
        self.p += 2
        return struct.unpack_from('<H', self.d, self.p - 2)[0]

    def u32(self):
        self.align()
        self.p += 4
        return struct.unpack_from('<I', self.d, self.p - 4)[0]

    def text(self):
        self.align()
        e = self.d.index(b'\0', self.p)
        s = self.d[self.p:e].decode('latin1')
        self.p = e + 1
        return s

    def rect(self):
        self.align()
        n = self.ub(5)
        r = [self.sb(n) for _ in range(4)]
        self.align()
        return r

    def matrix(self):
        self.align()
        a, b, c, d = 1.0, 0.0, 0.0, 1.0
        if self.ub(1):
            n = self.ub(5)
            a, d = self.sb(n) / 65536, self.sb(n) / 65536
        if self.ub(1):
            n = self.ub(5)
            b, c = self.sb(n) / 65536, self.sb(n) / 65536
        n = self.ub(5)
        x, y = self.sb(n), self.sb(n)
        self.align()
        return [a, b, c, d, x, y]

    def color(self, has_alpha):
        r, g, b = self.u8(), self.u8(), self.u8()
        return [r, g, b, self.u8() if has_alpha else 255]

    def cxform(self):
        self.align()
        add, mul, n = self.ub(1), self.ub(1), self.ub(4)
        m = [self.sb(n) / 256 for _ in range(4)] if mul else [1.0] * 4
        a = [self.sb(n) for _ in range(4)] if add else [0] * 4
        self.align()
        return m, a


def fill_style(b, version, morph):
    """(kind, color or (matrix, stops)); a morph gives a pair of them, for its start and its end."""
    alpha = version >= 3
    t = b.u8()
    n = 2 if morph else 1
    if t == 0:
        c = [b.color(alpha or morph) for _ in range(n)]
        return [('solid', x) for x in c]
    if t in (0x10, 0x12, 0x13):
        m = [b.matrix() for _ in range(n)]
        count = b.u8() & 15
        stops = [[] for _ in range(n)]
        for _ in range(count):
            for k in range(n):
                stops[k].append((b.u8(), b.color(alpha or morph)))
        if t == 0x13:
            for _ in range(n):
                b.u16()
        return [('linear' if t == 0x10 else 'radial', (m[k], stops[k])) for k in range(n)]
    if t in (0x40, 0x41, 0x42, 0x43):
        b.u16()
        for _ in range(n):
            b.matrix()
        return [('bitmap', None)] * n
    raise ValueError('fill type %#x' % t)


def line_style(b, version, morph):
    n = 2 if morph else 1
    w = [b.u16() for _ in range(n)]
    if version >= 4:
        b.align()
        b.ub(2)
        join, has_fill = b.ub(2), b.ub(1)
        b.ub(11)
        if join == 2:
            b.u16()
        if has_fill:
            f = fill_style(b, version, morph)
            return [(w[k], f[k]) for k in range(n)]
        return [(w[k], ('solid', b.color(True))) for k in range(n)]
    return [(w[k], ('solid', b.color(version >= 3 or morph))) for k in range(n)]


def styles(b, version, morph, read):
    count = b.u8()
    if count == 255:
        count = b.u16()
    return [read(b, version, morph) for _ in range(count)]


def records(b, version, with_styles):
    """The outline: a list of (fill0, fill1, line, points), with the style tables that each one belongs to."""
    out, tables = [], []
    nf, nl = b.ub(4), b.ub(4)
    x = y = f0 = f1 = ln = table = 0
    while True:
        if b.ub(1):
            if b.ub(1):
                n = b.ub(4) + 2
                if b.ub(1):
                    dx, dy = b.sb(n), b.sb(n)
                elif b.ub(1):
                    dx, dy = 0, b.sb(n)
                else:
                    dx, dy = b.sb(n), 0
                pts = [(x, y), (x + dx, y + dy)]
            else:
                n = b.ub(4) + 2
                cx, cy = x + b.sb(n), y + b.sb(n)
                pts = [(x, y), (cx, cy), (cx + b.sb(n), cy + b.sb(n))]
            x, y = pts[-1]
            out.append([table, f0, f1, ln, pts])
            continue
        flags = b.ub(5)
        if not flags:
            break
        if flags & 1:
            n = b.ub(5)
            x, y = b.sb(n), b.sb(n)
        if flags & 2:
            f0 = b.ub(nf)
        if flags & 4:
            f1 = b.ub(nf)
        if flags & 8:
            ln = b.ub(nl)
        if flags & 16 and with_styles:
            b.align()
            tables.append((styles(b, version, False, fill_style), styles(b, version, False, line_style)))
            table = len(tables)
            nf, nl = b.ub(4), b.ub(4)
    b.align()
    return out, tables


def mix(a, b, t):
    if isinstance(a, (list, tuple)):
        return type(a)(mix(p, q, t) for p, q in zip(a, b))
    return a if isinstance(a, str) or a is None else a + (b - a) * t


def paths(edges, side):
    """Edges with the same fill, joined to closed outlines."""
    groups = {}
    for table, f0, f1, ln, pts in edges:
        if side == 'line':
            if ln:
                groups.setdefault((table, ln), []).append(pts)
            continue
        if f1:
            groups.setdefault((table, f1), []).append(pts)
        if f0:
            groups.setdefault((table, f0), []).append(pts[::-1])
    out = {}
    for key, segs in groups.items():
        d, left = [], list(segs)
        while left:
            cur = left.pop(0)
            start, parts = cur[0], [cur]
            while parts[-1][-1] != start:
                follow = next((i for i, s in enumerate(left) if s[0] == parts[-1][-1]), None)
                if follow is None:
                    break
                parts.append(left.pop(follow))
            d.append('M%g %g' % start)
            for s in parts:
                d.append(('L%g %g' % s[1]) if len(s) == 2 else 'Q%g %g %g %g' % (s[1] + s[2]))
        out[key] = ' '.join(d)
    return out


class Movie:
    def __init__(self, path):
        d = Path(path).read_bytes()
        if d[:3] not in (b'GFX', b'FWS', b'CFX', b'CWS'):
            raise SystemExit('%s is not a movie of the game (hud.gfx).' % path)
        if d[:1] == b'C' or d[:3] == b'CFX':
            d = d[:8] + zlib.decompress(d[8:])
        self.d, self.defs, self.names, self.uid = d, {}, {}, 0
        b = Bits(d, 8)
        b.rect()
        for t, q, n in self.tags(b.p + 4, len(d)):
            if t in (2, 22, 32, 83, 39, 46, 84):
                self.defs[struct.unpack_from('<H', d, q)[0]] = (t, q, n)
            if t in (56, 76):
                b = Bits(d, q)
                for _ in range(b.u16()):
                    i = b.u16()
                    self.names[b.text()] = i

    def tags(self, p, end):
        while p < end:
            h = struct.unpack_from('<H', self.d, p)[0]
            p, t, n = p + 2, h >> 6, h & 63
            if n == 63:
                n = struct.unpack_from('<I', self.d, p)[0]
                p += 4
            yield t, p, n
            p += n
            if t == 0:
                return

    def place(self, t, q):
        b = Bits(self.d, q)
        f, g = b.u8(), b.u8() if t == 70 else 0
        r = {'move': f & 1}
        depth = b.u16()
        if g & 8 or (g & 16 and f & 2):
            b.text()
        if f & 2:
            r['id'] = b.u16()
        if f & 4:
            r['m'] = b.matrix()
        if f & 8:
            r['cx'] = b.cxform()
        if f & 16:
            r['ratio'] = b.u16()
        if f & 32:
            r['name'] = b.text()
        if f & 64:
            r['clip'] = b.u16()
        return depth, r

    def frames(self, i):
        return struct.unpack_from('<H', self.d, self.defs[i][1] + 2)[0]

    def display_list(self, i, frame):
        _, q, n = self.defs[i]
        show, now = {}, 1
        for t, p, _ in self.tags(q + 4, q + n):
            if t == 1:
                now += 1
                if now > frame:
                    break
            elif t in (26, 70):
                depth, r = self.place(t, p)
                old = dict(show.get(depth, {})) if r['move'] else {'since': now}
                if 'id' in r:
                    old['since'] = now
                old.update(r)
                show[depth] = old
            elif t == 28:
                show.pop(struct.unpack_from('<H', self.d, p)[0], None)
        return sorted(show.items()), min(now, frame)

    def shape(self, i, ratio, cx):
        t, q, n = self.defs[i]
        b = Bits(self.d, q + 2)
        version = {2: 1, 22: 2, 32: 3, 83: 4, 46: 3, 84: 4}[t]
        b.rect()
        if t in (46, 84):
            b.rect()
            if t == 84:
                b.rect(), b.rect(), b.u8()
            end = b.u32()
            end += b.p
            f, l = styles(b, version, True, fill_style), styles(b, version, True, line_style)
            first, _ = records(b, version, False)
            b = Bits(self.d, end)
            second, _ = records(b, version, False)
            edges = []
            for a, z in zip(first, second):
                p, r = a[4], z[4]
                if len(p) != len(r):  # a straight edge that becomes a curve
                    half = lambda s: [s[0], ((s[0][0] + s[1][0]) / 2, (s[0][1] + s[1][1]) / 2), s[1]] if len(s) == 2 else s
                    p, r = half(p), half(r)
                edges.append(a[:4] + [[tuple(round(v, 3) for v in mix(u, w, ratio)) for u, w in zip(p, r)]])
            tables = [([mix(x[0], x[1], ratio) for x in f], [mix(x[0], x[1], ratio) for x in l])]
        else:
            if t == 83:
                b.rect(), b.u8()
            tables = [([x[0] for x in styles(b, version, False, fill_style)], [x[0] for x in styles(b, version, False, line_style)])]
            edges, more = records(b, version, True)
            tables += [([x[0] for x in a], [x[0] for x in z]) for a, z in more]
        out = []
        fills = paths(edges, 'fill')
        for (table, k) in sorted(fills):
            paint, defs = self.paint(tables[table][0][k - 1], cx)
            out.append('%s<path fill-rule="evenodd" d="%s" %s/>' % (defs, fills[table, k], paint.replace('PAINT', 'fill')))
        lines = paths(edges, 'line')
        for (table, k) in sorted(lines):
            w, style = tables[table][1][k - 1]
            paint, defs = self.paint(style, cx)
            out.append('%s<path fill="none" stroke-linecap="round" stroke-linejoin="round" stroke-width="%g" d="%s" %s/>' %
                       (defs, max(w, 1), lines[table, k], paint.replace('PAINT', 'stroke')))
        return ''.join(out)

    @staticmethod
    def rgba(c, cx):
        m, a = cx
        v = [min(255, max(0, c[k] * m[k] + a[k])) for k in range(4)]
        return 'rgb(%d,%d,%d)' % tuple(round(x) for x in v[:3]), v[3] / 255

    def paint(self, style, cx):
        kind, v = style
        if kind == 'bitmap':
            return 'PAINT="none"', ''
        if kind == 'solid':
            c, o = self.rgba(v, cx)
            return 'PAINT="%s" PAINT-opacity="%g"' % (c, o), ''
        self.uid += 1
        m, stops = v
        box = 'x1="-16384" x2="16384" y1="0" y2="0"' if kind == 'linear' else 'cx="0" cy="0" r="16384"'
        s = ''.join('<stop offset="%g" stop-color="%s" stop-opacity="%g"/>' % ((r / 255,) + self.rgba(c, cx)) for r, c in stops)
        return 'PAINT="url(#g%d)"' % self.uid, '<%sGradient id="g%d" gradientUnits="userSpaceOnUse" %s gradientTransform="matrix(%s)">%s</%sGradient>' % (
            kind, self.uid, box, ' '.join('%.9g' % x for x in m), s, kind)

    def draw(self, i, frame, ratio=0.0, cx=((1.0,) * 4, (0,) * 4), inner=None):
        if i not in self.defs:
            return ''
        if self.defs[i][0] != 39:
            return self.shape(i, ratio, cx)
        items, now = self.display_list(i, frame)
        out, clips = [], []
        for depth, r in items:
            while clips and depth > clips[-1]:
                out.append('</g>')
                clips.pop()
            if 'id' not in r:
                continue
            m, a = r.get('cx', ((1.0,) * 4, (0,) * 4))
            both = tuple(p * q for p, q in zip(cx[0], m)), tuple(q * p + z for p, q, z in zip(cx[0], a, cx[1]))
            child = r['id']
            f = 1
            if child in self.defs and self.defs[child][0] == 39:
                f = inner if inner else (now - r['since']) % self.frames(child) + 1
            body = self.draw(child, f, r.get('ratio', 0) / 65535, both)
            body = '<g transform="matrix(%s)">%s</g>' % (' '.join('%.9g' % x for x in r.get('m', (1, 0, 0, 1, 0, 0))), body)
            if 'clip' in r:
                self.uid += 1
                out.append('<mask id="c%d" style="mask-type:alpha" maskUnits="userSpaceOnUse" x="-9999" y="-9999" width="19998" height="19998">%s</mask><g mask="url(#c%d)">' % (self.uid, body, self.uid))
                clips.append(r['clip'])
            else:
                out.append(body)
        return ''.join(out) + '</g>' * len(clips)

    def svg(self, symbol, frame, inner, x=0, y=0, size=SIZE):
        return '<svg xmlns="http://www.w3.org/2000/svg" x="%d" y="%d" width="%d" height="%d" viewBox="0 0 %d %d">%s</svg>' % (
            x, y, size, size, SIZE * 20, SIZE * 20, self.draw(self.names[symbol], frame, inner=inner))


def browser():
    roots = [os.environ.get(k, '') for k in ('ProgramFiles(x86)', 'ProgramFiles', 'LOCALAPPDATA')]
    for tail in (r'Microsoft\Edge\Application\msedge.exe', r'Google\Chrome\Application\chrome.exe'):
        for r in roots:
            if r and (Path(r) / tail).exists():
                return str(Path(r) / tail)
    raise SystemExit('Microsoft Edge or Chrome is needed, and neither was found.')


def png(svg, out, w, h, background='00000000'):
    out = Path(out).resolve()
    if out.exists():
        out.unlink()
    tmp = Path(tempfile.mkdtemp(prefix='hud-meters-'))
    try:
        page = tmp / 'icon.html'
        page.write_text('<!doctype html><style>*{margin:0}svg{display:block}body{overflow:hidden}</style>' + svg, 'utf8')
        subprocess.run([browser(), '--headless=new', '--disable-gpu', '--no-first-run', '--hide-scrollbars', '--user-data-dir=' + str(tmp / 'p'),
                        '--force-device-scale-factor=1', '--default-background-color=' + background, '--window-size=%d,%d' % (w, h),
                        '--screenshot=' + str(out), page.as_uri()], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)
        end = time.time() + 60  # Edge can go on in the background after the command returns
        while not (out.exists() and out.read_bytes()[-8:-4] == b'IEND'):
            if time.time() > end:
                raise SystemExit('The browser made no picture.')
            time.sleep(0.2)
        time.sleep(0.5)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def sheet(movie, out):
    cell, body, y = 128, [], 0
    for symbol in ('TemperamentComp', 'RelationshipComp'):
        for f in range(1, movie.frames(movie.names[symbol]) + 1):
            body.append('<text x="4" y="%d" font-size="16" fill="white">%s %d</text>' % (y + 70, symbol[:4], f))
            kids, _ = movie.display_list(movie.names[symbol], f)
            count = max([movie.frames(r['id']) for _, r in kids if movie.defs.get(r.get('id'), (0,))[0] == 39] + [1])
            for k in range(8):
                inner = 1 + (count - 1) * k // 7
                body.append(movie.svg(symbol, f, inner, 90 + k * cell, y, cell - 8))
                body.append('<text x="%d" y="%d" font-size="11" fill="white">%d</text>' % (94 + k * cell, y + 120, inner))
            y += cell
    png('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d">%s</svg>' % (90 + 8 * cell, y, ''.join(body)), out, 90 + 8 * cell, y, '404860ff')


if __name__ == '__main__':
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    m, folder = Movie(sys.argv[1]), Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    if '--all' in sys.argv:
        sheet(m, folder / 'sheet.png')
    for name, (symbol, frame, inner) in ICONS.items():
        png(m.svg(symbol, frame, inner, size=PIXELS), folder / (name + '.png'), PIXELS, PIXELS)
        print(folder / (name + '.png'))
