"""Validate packaged Signal fields, colour data and mesh winding independently.

The companion Colony.test.cjs and FrontierTraversal.audit.cjs carry out nav and
jump tests. This reader focuses on renderer input, registered terrain metadata,
beacon anchors, doors and destructible placements before cooking.
"""
from pathlib import Path
from struct import unpack_from, iter_unpack
from collections import Counter, deque
import math
import re
import zlib

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Content' / 'FrontierData'
SOURCE = ROOT / 'Source' / 'Frontier'


def rows(file):
    text = (SOURCE / file).read_text('utf-8')
    return [tuple(map(int, row.split(','))) for row in re.findall(r'\{([-\d,]+)\}', text)]


def parse_missions():
    """Decode the binary routes delivered to UE independently from the writer."""
    data = (DATA/'VoyageRoutes.bin').read_bytes()
    assert data[:4]==b'FCR5'
    ptr = 4
    def integer():
        nonlocal ptr
        ptr+=4
        return unpack_from('<i', data, ptr-4)[0]
    def point():
        nonlocal ptr
        ptr+=12
        return tuple(v*.01 for v in unpack_from('<fff', data, ptr-12))
    out = {}
    for level in range(17,22):
        assert integer()==level and integer()==12 and integer()==1241
        ptr+=1241*4
        jobs=[]
        for _ in range(integer()):
            jobs.append(point())
            for _ in range(2):
                length=integer()
                assert 0<length<512
                assert data[ptr:ptr+length].decode().strip()
                ptr+=length
            ptr+=4
        extras=[point() for _ in range(integer())]
        posts=[point() for _ in range(integer())]
        assert len(jobs)==14 and len(extras)==4 and len(posts)==63
        out[level]=jobs+extras+posts
    assert ptr==len(data)
    return out


def walk(mid,hulls,world,shields,anchors):
    """Walk with every breakable and vault still intact. No jump required.

    The standalone floor audit covers raised Z. Here we separately confirm
    that each ramp base is accessible with all late game dressing in place.
    """
    stride=161
    length=4*628
    grid=bytearray(stride*length)
    def cell(x,y):
        return (round(x*4)+16)*stride+round(y*4)+80
    def block(x,y,d,w,yaw=0):
        c,s=math.cos(math.radians(yaw)),math.sin(math.radians(yaw))
        u,v=d*.5,w*.5
        ex=math.ceil(4*(abs(u*c)+abs(v*s)+.56))
        ey=math.ceil(4*(abs(u*s)+abs(v*c)+.56))
        px,py=round(x*4),round(y*4)
        for i in range(px-ex,px+ex+1):
            for j in range(py-ey,py+ey+1):
                dx,dy=i*.25-x,j*.25-y
                a=max(0,abs(dx*c+dy*s)-u)
                b=max(0,abs(dy*c-dx*s)-v)
                if a*a+b*b<=.52*.52 and -16<=i<length-16 and -80<=j<=80:
                    grid[(i+16)*stride+j+80]=1
    for x,y,z,d,w,h,yaw,_,ground in hulls:
        if not ground and z*.01-h*.5<2:
            block(x*.01,y*.01,d,w,yaw)
    targets=[(6,0,0),(196.6,0,0),(346.6,0,0),(546.6,0,0),
             (550,0,0),(555,0,0),(568.5,0,0),(575,0,0),(611,0,0)]
    for i in (1,4,7,10):
        block(i*50+9.37,0,4.74,5.4)
        block(i*50+40.63,0,4.74,5.4)
        targets.extend((i*50+x,0,0) for x in (6,25,44))
    specs=[(1.25,1.25),(1.25,1.25),(1.65,1.65),(.75,3.2),(1.65,1.65)]
    for _,k,x,y,_,yaw in world:
        if k<0:
            block(x*.01,y*.01,4.94,4.96,yaw)
            targets.append((x*.01,y*.01-math.sin(math.radians(yaw))*3.44,0))
        else:
            block(x*.01,y*.01,*specs[k],yaw)
    for _,_,x,y,_,d,w,_ in shields:
        block(x*.01,y*.01,d*.01,w*.01)
    start=cell(6,0)
    assert not grid[start]
    grid[start]=2
    q=deque([start])
    while q:
        i=q.popleft()
        assert stride<i<len(grid)-stride and 0<i%stride<stride-1, (mid,'outside hull')
        for j in (i-stride,i+stride,i-1,i+1):
            if not grid[j]:
                grid[j]=2
                q.append(j)
    for x,y,z in targets+anchors:
        if z>4:
            assert abs(y)<2.18 and 16 < x%50 < 34
        else:
            assert grid[cell(x,y)]==2,(mid,x,y,z,'unreachable in furnished mission')
    return grid.count(2)


def check(mid):
    package = (DATA / f'Colony{mid}.bin').read_bytes()
    magic, index, length = unpack_from('<4sii', package)
    assert magic == b'FCO5' and index == mid
    b = zlib.decompress(package[12:])
    assert len(b) == length and length < 48*1024*1024
    nh, = unpack_from('<i', b)
    step = 4+36*nh
    hulls = list(iter_unpack('<8fi', b[4:step]))
    terrain = (SOURCE/'FrontierVoyageTerrain.inl').read_text('ascii')
    signatures = re.findall(r'0x(\w{8})u', terrain)
    v = 2166136261
    for byte in b[:step]:
        v = (v ^ byte) * 16777619 & 0xFFFFFFFF
    assert int(signatures[mid-17], 16) == v
    chunks, = unpack_from('<i', b, step)
    step += 4
    winding, colours, active, groups = Counter(), set(), set(), set()
    lights = Counter()
    upper, bleeders = set(), []
    probes = {17:[(31,11,6.85),(39,11,6.85)],18:[(24,-11,1.10)],
              19:[(x,y,3.8) for x in (20.2,31.8) for y in (-7.5,7.5)]+[(26,0,.12)],
              20:[(26,0,2.1)],21:[(x,y,1.9) for x in (20,32) for y in (-7,7)]+[(42,0,2.2)]}
    for sec in (0,3,6,9):
        for x,y,z in probes[mid]:
            # Each centre has a physical fixture, except the walkable inlaid core.
            if mid==19 and y==0:
                continue
            assert any(abs(X*.01-(x+sec*50))<d/2+.1 and abs(Y*.01-y)<w/2+.1 and
                       abs(Z*.01-z)<h/2+.58 for X,Y,Z,d,w,h,_,_,ground in hulls if not ground)
    for _ in range(chunks):
        sec, cut, lamp, pad, nv, ni = unpack_from('<4Bii', b, step)
        step += 12
        if cut==2:
            upper.add(sec)
        assert sec<12 and cut<=2 and lamp<7 and pad==0
        assert nv<65536 and ni%3==0
        groups.add((sec,cut,lamp))
        if lamp:
            active.add(sec)
            lights[lamp]+=nv
        vertices = list(iter_unpack('<iiibbbBBB', b[step:step+18*nv]))
        step += 18*nv
        colours.update(v[6:] for v in vertices)
        for i,j,k in iter_unpack('<HHH', b[step:step+ni*2]):
            x,y,z,nx,ny,nz,*_ = vertices[i]
            u,v,w = vertices[j][:3]
            a,b0,c = vertices[k][:3]
            u,v,w = u-x,v-y,w-z
            a,b0,c = a-x,b0-y,c-z
            dot = (v*c-w*b0)*nx + (w*a-u*c)*ny + (u*b0-v*a)*nz
            winding['front' if dot<0 else 'flipped' if dot>0 else 'zero'] += 1
            if dot>=0 and len(bleeders)<3:
                bleeders.append((sec,x,y,z,u,v,w,a,b0,c,dot))
        step += 2*ni
    assert step == len(b)
    assert len(active)==12 and upper=={1,4,7,10}
    assert len(colours)>1000 and sum(lights.values())>750
    assert not bleeders,(mid,winding,bleeders)
    world = [row for row in rows('FrontierWorldSites.inl') if row[0]==mid]
    assert len(world)==53 and world[0][1]==-1
    assert {row[1] for row in world}==set(range(-1,5))
    shields = [row for row in rows('FrontierHabitatSites.inl') if row[0]==mid]
    assert len(shields)==11
    for _,k,x,y,z,yaw in world:
        for x0 in (600,7500,20000,35000,42350,55000,56850,57500,61100):
            assert math.hypot(x-x0,y)>400
        for _,_,u,v,h,d,w,height in shields:
            gap=math.hypot(max(0,abs(x-u)-d/2),max(0,abs(y-v)-w/2))
            assert gap>=(275 if k<0 else 195 if k==3 else 104)
    cells=walk(mid,hulls,world,shields,parse_missions()[mid])
    print(f'M{mid}: {winding["front"]:,} triangles face outward, {len(colours):,} RGBs, '
          f'{sum(lights.values()):,} emissive vertices, {len(world)-1} objects, 11 shields, '
          f'{len(probes[mid])*4} effect centres, {cells:,} reachable cells', flush=True)


if __name__ == '__main__':
    for mid in range(17,22):
        check(mid)
