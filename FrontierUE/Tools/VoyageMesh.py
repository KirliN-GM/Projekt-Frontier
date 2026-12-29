"""FCO5 shape library for the Signal campaign.

Author all dimensions in metres. +X is travel, +Y is the right bank.
Normals are the exterior cross product, while UE wants the reversed winding.
All procedural detail is baked offline. There is no procedural work at runtime.
"""
from collections import defaultdict
from contextlib import contextmanager
from functools import lru_cache
from math import cos, sin, tau, radians, sqrt, floor
from random import Random
from struct import Struct, pack
import zlib

VERTEX = Struct('<iiibbbBBB')
HULL = Struct('<8fi')
PALETTES = {
    # Walking tiles, wall armour, painted metal, route paint.
    17: (0x536781, 0x364861, 0xAB3044, 0xD6B85D),
    18: (0x687D7D, 0x324F56, 0xA96439, 0xE9BE77),
    19: (0x788693, 0x36495E, 0xBA9D67, 0xBBD6DB),
    20: (0x475361, 0x2E3A4B, 0x4D865C, 0x8ABCD3),
    21: (0x5E747D, 0x374F5C, 0xB77E54, 0xE8CB72),
}
BLACK, RUBBER, IRON, STEEL, NICKEL, IVORY = 0x101822, 0x222C38, 0x3B4855, 0x778893, 0xB1BDC0, 0xDCDDCE
BRASS, RUST, TEAL, GLASS, BLOOD = 0xBA8F53, 0x88503F, 0x208796, 0x113C58, 0x5E2E37
LAMP = (0, 0xFF6522, 0x57FFC0, 0x48DFFF, 0xFF53D7, 0xFFCE68, 0xEBF6FF)
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


@lru_cache(maxsize=4096)
def rgb(c):
    return c >> 16, (c >> 8) & 255, c & 255


@lru_cache(maxsize=4096)
def tone(c, gain):
    a, b, d = rgb(c)
    return (min(255, int(a*gain)) << 16) | (min(255, int(b*gain)) << 8) | min(255, int(d*gain))


def plus(a, b):
    return (a[0]+b[0], a[1]+b[1], a[2]+b[2])


def minus(a, b):
    return (a[0]-b[0], a[1]-b[1], a[2]-b[2])


def mul(a, s):
    return (a[0]*s, a[1]*s, a[2]*s)


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def unit(a):
    x, y, z = a
    return mul(a, 1/sqrt(x*x+y*y+z*z))


@lru_cache(maxsize=256)
def circle(n, start=0, sweep=360):
    return [(cos(radians(start+sweep*i/n)), sin(radians(start+sweep*i/n))) for i in range(n+1)]


def local_box(d, w, bevel):
    a, b = d/2, w/2
    k = min(a*.85, b*.85, bevel)
    if not k:
        return [(-a, -b), (a, -b), (a, b), (-a, b)]
    return [(-a+k, -b), (a-k, -b), (a, -b+k), (a, b-k),
            (a-k, b), (-a+k, b), (-a, b-k), (-a, -b+k)]


def cm(x):
    return int(x + (.5 if x >= 0 else -.5))


class Scene:
    def __init__(self, mid):
        self.mid = mid
        self.tile, self.wall, self.accent, self.stripe = PALETTES[mid]
        self.hulls = []
        self.entries = []
        self.chunks = {}
        self.groups = defaultdict(list)
        self.nverts = 0
        self.nfaces = 0
        self.emission = 0

    def begin(self, sector):
        self.i = sector
        self.rng = Random(self.mid * 0x6A4D + sector)
        self.origin, self.c, self.s, self.yaw, self.cut = (50*sector, 0, 0), 1, 0, 0, 0
        self.span = 50 if sector < 11 else 70
        self.lights = defaultdict(list)

    def loc(self, x, y, z):
        a, b, d = self.origin
        return (a+self.c*x-self.s*y, b+self.s*x+self.c*y, d+z)

    @contextmanager
    def at(self, x=0, y=0, z=0, yaw=0, cut=None):
        state = self.origin, self.c, self.s, self.yaw, self.cut
        self.origin = self.loc(x, y, z)
        if yaw:
            self.yaw += yaw
            self.c, self.s = cos(radians(self.yaw)), sin(radians(self.yaw))
        if cut is not None:
            self.cut = cut
        try:
            yield
        finally:
            self.origin, self.c, self.s, self.yaw, self.cut = state

    def glow(self, x, y, z, color, radius, strength=1):
        """Diffuse spill baked onto adjacent finishes. Never adds a dynamic light."""
        a, b, d = self.loc(x, y, z)
        k = strength*0.49
        r, g, bl = rgb(LAMP[color] if color < len(LAMP) else color)
        for i in range(floor((a-radius)/4), floor((a+radius)/4)+1):
            for j in range(floor((b-radius)/4), floor((b+radius)/4)+1):
                self.lights[i, j].append((a, b, d, 1/(radius*radius), r*k, g*k, bl*k))

    def solid(self, x, y, z, d, w, h, kind='Fixed', pitch=0):
        pos = self.loc(x, y, z)
        assert 0 < min(d, w, h) <= max(d, w, h) < 700
        body = HULL.pack(*(p*100 for p in pos), d, w, h, self.yaw, pitch, kind in ('Ground', 'RaisedDeck'))
        if kind != 'Fixed':
            self.entries.append((self.mid, *map(cm, HULL.unpack(body)[:3]), kind))
        self.hulls.append(body)

    def face(self, points, color, light=0, normal=None):
        v = len(points)
        key = self.i, self.cut, light
        group = self.groups[key]
        if not group or group[-1][2]+v > 65535:
            group.append([bytearray(), bytearray(), 0])
        verts, indices, first = group[-1]
        if normal is None:
            n = unit(cross(minus(points[1], points[0]), minus(points[2], points[0])))
        else:
            n = normal
        nx, ny, nz = n
        a, b, d = round((nx*self.c-ny*self.s)*127), round((ny*self.c+nx*self.s)*127), round(nz*127)
        cr, cg, cb = rgb(color if not light else LAMP[light])
        # Contact darkening at skirtings and lower edges of machinery.
        light_bins = self.lights.get
        for p in points:
            x, y, z = self.loc(*p)
            if not light:
                gain = 1 - max(0., .22-z*.21)*(1-abs(nz))
                dr = dg = db = 0
                for u, t, f, falloff, r, g, bl in light_bins((floor(x*.25), floor(y*.25)), ()):
                    dx, dy, dz = u-x, t-y, f-z
                    delta = 1-(dx*dx+dy*dy+dz*dz)*falloff
                    if delta > 0 and a*dx+b*dy+d*dz >= -5:
                        dr += r*delta*delta
                        dg += g*delta*delta
                        db += bl*delta*delta
                R, G, B = min(255, int(cr*gain+dr)), min(255, int(cg*gain+dg)), min(255, int(cb*gain+db))
            else:
                R, G, B = cr, cg, cb
            verts.extend(VERTEX.pack(round(x*1000), round(y*1000), round(z*1000), a, b, d, R, G, B))
        for k in range(2, v):
            indices.extend(pack('<HHH', first, first+k, first+k-1))
        group[-1][2] += v
        self.nverts += v
        self.nfaces += v-2
        if light:
            self.emission += v

    def panel(self, x, y, z, d, w, color, bevel=0, light=0):
        self.face([(x+a, y+b, z) for a, b in local_box(d, w, bevel)], color, light, Z)

    def box(self, x, y, z, d, w, h, color, bevel=0, light=0, kind=None, pitch=0):
        if kind:
            self.solid(x, y, z, d, w, h, kind, pitch)
        rim = local_box(d, w, bevel)
        if pitch:
            c, s = cos(radians(pitch)), sin(radians(pitch))
            lo = [(x+c*u+s*h/2, y+v, z+s*u-c*h/2) for u, v in rim]
            hi = [(x+c*u-s*h/2, y+v, z+s*u+c*h/2) for u, v in rim]
        else:
            lo = [(x+u, y+v, z-h/2) for u, v in rim]
            hi = [(x+u, y+v, z+h/2) for u, v in rim]
        self.face(hi, color, light)
        if z-h/2+self.origin[2]>.01 or pitch:
            self.face(lo[::-1], tone(color, .72), light)
        for j in range(len(rim)):
            self.face([lo[j-1], lo[j], hi[j], hi[j-1]],
                      tone(color, 1.10 if bevel and j % 2 == 0 else .9), light)

    def pipe(self, p, q, radius, color, n=10, light=0, taper=None, cap=True):
        """Arbitrary axis, optional end-radius for flared housings."""
        axis = unit(minus(q, p))
        right = unit(cross(Y if abs(axis[2]) > .8 else Z, axis))
        side = cross(axis, right)
        arms = [plus(mul(right, c), mul(side, s)) for c, s in circle(n)[:-1]]
        bottom = [plus(p, mul(a, radius)) for a in arms]
        top = [plus(q, mul(a, taper or radius)) for a in arms]
        if cap:
            self.face(bottom[::-1], tone(color, .88), light)
            self.face(top, color, light)
        for j in range(n):
            self.face((bottom[j-1], bottom[j], top[j], top[j-1]), color, light)

    def cyl(self, x, y, z, r, h, color, n=12, light=0, taper=None):
        self.pipe((x,y,z-h/2), (x,y,z+h/2), r, color, n, light, taper)

    def arc(self, x, y, z, r, width, color, n=24, light=0, start=0, sweep=360):
        inner = r-width
        assert inner > 0
        rim = circle(n, start, sweep)
        for i in range(n):
            c, s = rim[i]
            a, b = rim[i+1]
            self.face(((x+c*inner,y+s*inner,z), (x+c*r,y+s*r,z),
                       (x+a*r,y+b*r,z), (x+a*inner,y+b*inner,z)), color, light, Z)

    def wire(self, path, radius, color, n=6, light=0):
        """Joined polyline with a continuous mitered cross section."""
        previous = None
        tangent = None
        for i, p in enumerate(path):
            forward = unit(minus(path[i+1], p)) if i+1<len(path) else tangent
            axis = unit(plus(forward, tangent)) if tangent else forward
            tangent = forward
            if previous is None:
                right = unit(cross(Y if abs(axis[2])>.8 else Z, axis))
            else:
                right = unit(cross(side, axis))
            side = cross(axis, right)
            rim = [plus(p, plus(mul(right, radius*c), mul(side, radius*s))) for c,s in circle(n)[:-1]]
            if previous:
                for j in range(n):
                    self.face((previous[j-1], previous[j], rim[j], rim[j-1]), color, light)
            previous = rim

    def occlusion(self):
        """Approximate low-angle ambient occlusion from the neighbouring hulls.

        Baked vertex colour is compatible with the unshadowed mobile fallback.
        No painted drop shadows, translucent overdraw or per-pixel pass needed.
        We use the yaw of each volume in the closest-point query. Evaluate only
        upper faces near the deck and never touch the powered light groups.
        """
        bins = defaultdict(list)
        for hull in self.hulls:
            x,y,z,d,w,h,yaw,pitch,ground = HULL.unpack(hull)
            if ground or pitch or z-h*50>55:
                continue
            x, y = x*.01, y*.01
            c, s = cos(radians(yaw)), sin(radians(yaw))
            u, v = d*.5, w*.5
            reach = min(2.28,1.05+h*.22)
            extent = (abs(u*c)+abs(v*s)+reach,abs(u*s)+abs(v*c)+reach)
            for i in range(floor((x-extent[0])*.25),floor((x+extent[0])*.25)+1):
                for j in range(floor((y-extent[1])*.25),floor((y+extent[1])*.25)+1):
                    bins[i,j].append((x,y,u,v,c,s,1./reach**2))
        for (_,cut,lamp), chunks in self.groups.items():
            if lamp or cut:
                continue
            for vertices, _, count in chunks:
                for offset in range(0,18*count,18):
                    x,y,z,_,_,nz,r,g,b = VERTEX.unpack_from(vertices,offset)
                    if z>150 or nz<100:
                        continue
                    x, y = x*.001, y*.001
                    ambient = 1.
                    for a, t, u, v, c, s, k in bins.get((floor(x*.25), floor(y*.25)),()):
                        dx, dy = x-a, y-t
                        du = max(0,abs(dx*c+dy*s)-u)
                        dv = max(0,abs(dy*c-dx*s)-v)
                        dist = (du*du+dv*dv)*k
                        if dist<1:
                            ambient = min(ambient,1.-.56*(1.-sqrt(dist))**1.45)
                    if ambient<1:
                        vertices[offset+15:offset+18] = bytes((round(r*ambient),round(g*ambient),round(b*ambient)))

    def export(self):
        self.occlusion()
        prefix = pack('<i', len(self.hulls))+b''.join(self.hulls)
        signature = 2166136261
        for value in prefix:
            signature = ((signature ^ value)*16777619) & 0xFFFFFFFF
        count = sum(map(len, self.groups.values()))
        assert 400 <= len(self.hulls) <= 4096
        assert 10 < count <= 512 and 150000 < self.nverts <= 1500000 and self.nfaces > 50000
        assert len({k[:4] for k in self.entries}) == len(self.entries)
        stream = bytearray(prefix + pack('<i', count))
        for (i, cut, light), chunks in sorted(self.groups.items()):
            for vertices, indices, num in chunks:
                stream.extend(pack('<BBBBii', i, cut, light, 0, num, len(indices)//2))
                stream.extend(vertices)
                stream.extend(indices)
        assert len(stream) <= 48*1024*1024
        b = b'FCO5' + pack('<ii', self.mid, len(stream)) + zlib.compress(stream, 6)
        print(f'M{self.mid}: {len(self.hulls)} hulls, {self.nverts:,} vertices, {self.nfaces:,} triangles, '
              f'{count} chunks, {len(b)/1048576:.2f} MiB ({len(stream)/1048576:.2f} unpacked)', flush=True)
        return b, signature, self.entries
