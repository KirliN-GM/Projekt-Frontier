"""Shared shipbuilding kit: hull bays, painted decks, service galleries and upper crossings."""
from math import hypot, sin, cos, atan2, radians, degrees
from VoyageMesh import (BLACK, RUBBER, IRON, STEEL, NICKEL, IVORY, BRASS, RUST, TEAL, GLASS,
                        LAMP, tone, X, Y, Z, circle)
from VoyageManifest import HEROES, BRIDGES

SIDES = (-1, 1)


def striped(g, x, y, z, length, width, n, color, angle=.48):
    # Slanted deck hazard marks with real polygon edges.
    for i in range(n):
        a = x - length/2 + length*i/n
        b = a + length/(2*n)
        g.face(((a,y-width/2,z), (b,y-width/2,z),
                (b+angle*width,y+width/2,z), (a+angle*width,y+width/2,z)), color)


def digits(g, x, y, z, value, color, size=1):
    # Stencilled bay numbers in the plane of the deck, legible from entry.
    segments = ('abcefg','cf','acdeg','acdfg','bcdf','abdfg','abdefg','acf','abcdefg','abcdfg')
    for digit,dy in zip(f'{value:02d}',(-.39,.39)):
        for seg in segments[int(digit)]:
            j = ord(seg)-97
            xx = x+(.55,.28,.28,0,-.28,-.28,-.55)[j]*size
            yy = y+(dy+(0,-.29,.29,0,-.29,.29,0)[j])*size
            d,w = (.09,.52) if j in (0,3,6) else (.45,.09)
            g.panel(xx, yy, z, d*size, w*size, color, .025*size)


def chevron(g, x, y, z, color, width=1.6):
    for sign in SIDES:
        with g.at(x,y+sign*width/4,z,sign*32):
            g.panel(0,0,0,.13,width*.59,color)


def light_field(g):
    i = g.i
    for s in SIDES:
        for x in range(5, g.span, 10):
            g.glow(x, s*15, 2.1, 6 if g.mid == 19 else 3, 5, .47)
        for x in (4,46):
            g.glow(x,s*7.8,1.3,1 if g.mid == 17 else 5,4,.65)
    if i in BRIDGES:
        for x in (17.3,32.7):
            for s in SIDES:
                g.glow(x,s*2.7,1.4,3,3.8,.73)
    if i in HEROES:
        if g.mid == 17:
            for x in (31,39):
                g.glow(x,11,2,1,6,.83)
            g.glow(15,9,1,5,5,.67)
        elif g.mid == 18:
            for s in SIDES:
                g.glow(36,s*11,1.5,5,7,.68)
                g.glow(11,s*11.5,2,5,5,.77)
            g.glow(24,-11,1.5,3,5.5,.88)
        elif g.mid == 19:
            g.glow(26,0,1,3,6,1.20)
            for x in (20.2,31.8):
                for s in SIDES:
                    g.glow(x,s*7.5,3.6,3,4,.83)
        elif g.mid == 20:
            g.glow(26,0,2,2,7,.88)
        else:
            for x in (20,32):
                for s in SIDES:
                    g.glow(x,s*7,1.8,3,5.5,1.30)
            g.glow(42,0,2,3,6,1.4)


def floor(g):
    m = g.mid
    # Match the 5 m collision pitch with a continuous backing plate. Backing
    # sits 16 mm below top to retain seams without trapping a mobile capsule.
    for x in range(0,g.span,5):
        g.solid(x+2.5,0,-.19,5,32.2,.38,'Ground')
        g.panel(x+2.5,0,-.102,5.002,32.16,BLACK)
    def end(x):
        g.solid(x,0,-.19,2,32.2,.38,'Ground')
        g.panel(x,0,-.016,2,32.16,IRON)
    if not g.i:
        end(-1)
    if g.i == 11:
        end(71)
    tint = (1.0, .87, .98, 1.05, .91, .93, 1.09, 1.02, .94, 1.0, .97, .90)[g.i]
    cell = 2.5 if m in (17,19) else 2
    for j in range(round(g.span/cell)):
        x = (j+.5)*cell
        for k in range(-8,8):
            y = 2*k+1
            base = g.tile
            if abs(y)>=9:
                base = 0x7B7062 if m==18 else 0xA28D65 if m==21 else tone(base,.79)
            if m==17 and abs(y)<5:
                base = 0x3E506B
            elif m==20 and abs(y)<3:
                base = 0x363E48
            elif m==21 and abs(y)<=3:
                base = 0x94A7AE
            elif m==18 and abs(y)<=3:
                base = 0x607879
            c = tone(base,tint*g.rng.choice((.94,.97,.99,1.,1.02,1.04)))
            if service_cell(g,j,k):
                grating(g,x,y,cell)
                continue
            # A stamped joint has a recessed dark flange, a narrow burnished
            # edge and a clipped face. Keep the grooves clear at phone scale.
            if abs(y)<9:
                g.panel(x,y,-.007,cell-.012,1.984,tone(c,.57),.048)
                g.panel(x-.009,y-.008,-.004,cell-.046,1.955,tone(c,1.38),.079)
                g.panel(x,y,0,cell-.071,1.93,c,.094 if m!=20 else .054)
                if (k+j+g.i)%4==1:
                    for t in SIDES:
                        dx, dy = t*(cell/2-.186), t*.841
                        g.panel(x+dx,y+dy,.006,.117,.127,tone(c,.49),.034)
                        g.panel(x+dx-.008,y+dy-.01,.009,.067,.067,tone(c,1.41))
            else:
                g.panel(x,y,0,cell-.021,1.978,c,.086 if m!=20 else .02)
            if g.rng.random()<.30:
                for s in SIDES:
                    g.panel(x+s*(cell*.5-.098),y+s*.78,.005,.046,.16,tone(c,.56))
            if abs(y)==15 or m==20 and abs(y)==5 and j%3==0:
                g.panel(x,y,.007,cell-.22,1.69,RUBBER,.12)
                for q in range(8):
                    g.panel(x+(q-3.5)*((cell-.46)/8),y,.012,.075,1.57,c)
        if j%2==0 and m in (17,20,21):
            g.panel(x,0,.009,cell*.55,.16,g.stripe if m==17 else tone(g.stripe,.66))
    for s in SIDES:
        # Drainage runs and guide lines frame the combat routes.
        a = (4.72,7.88,10.28,7.58,4.14)[m-17]*s
        for j in range(g.span//5):
            x = j*5+2.5
            g.panel(x,a,.012,4.985,.245,BLACK)
            g.panel(x,a,.015,4.82,.14,tone(g.wall,1.22))
            g.panel(x,a+s*.235,.010,4.84,.045,IVORY if m==17 else g.stripe)
            if j%2==0:
                g.panel(x,a,.023,.82,.071,0,light=3 if m in (18,21) else 5)
    if g.i != 11:
        fittings(g)
        digits(g,3.5,-2.36,.026,g.i+1,tone(IVORY,.83),1.4)
        chevron(g,4.3,2.1,.022,g.stripe)
        if m==17:
            striped(g,46,-.38,.014,4.1,4,5,IVORY)
        elif m==20:
            for s in SIDES:
                chevron(g,46,s*4.5,.024,STEEL,1.18)
    else:
        for r,w,c in ((11,.14,g.stripe),(11.3,.048,NICKEL),(10.75,.066,NICKEL)):
            g.arc(25,0,.025,r,w,c,64)
        for a in range(0,360,15):
            with g.at(25,0,yaw=a):
                g.panel(10.24,0,.026,.55,.09,g.stripe)
        g.arc(61,0,.032,5.8,.18,NICKEL,48)
        g.arc(61,0,.031,5.48,.055,0,48,2)
        for s in SIDES:
            g.panel(61,s*1.52,.025,4.1,.45,IVORY)
        g.panel(61,0,.025,.5,2.59,IVORY)


def wall_bay(g, index, lamp):
    # Local +Y towards the hull. Both banks use the same handed door fittings.
    g.solid(0,.35,4.15,5.01,.70,8.3)
    g.box(0,.35,1.69,5,.70,3.38,g.wall)
    g.box(0,-.062,.17,4.98,.16,.34,RUBBER)
    g.box(0,-.089,.36,4.98,.097,.06,STEEL)
    g.box(-2.39,-.08,1.86,.21,.23,3.04,IRON,.04)
    g.box(-2.39,-.199,2.61,.12,.04,.57,NICKEL)
    g.box(0,-.032,2,4.36,.086,2.54,tone(g.wall,1.17),.04)
    # Foreground wall tops remain closed when the third-person cover is cut.
    g.box(0,.27,3.34,4.96,.97,.13,IRON)
    g.panel(0,.27,3.408,4.68,.78,BLACK,.055)
    if index%3==1:
        for j in range(8):
            g.panel((j-3.5)*.51,.27,3.414,.29,.67,STEEL)
    else:
        g.panel(0,.27,3.414,3.94,.53,tone(g.wall,1.14),.12)
    if index%3==0:
        g.box(0,-.112,1.96,2.77,.14,1.52,IRON)
        g.box(0,-.196,1.96,2.55,.069,1.35,BLACK)
        for j in range(6):
            g.box(0,-.229,1.46+j*.2,2.45,.102,.056,STEEL)
    elif index%3==1:
        g.box(.2,-.09,1.94,3.46,.06,1.6,RUBBER)
        g.box(.2,-.136,1.94,3.30,.039,1.4,GLASS)
        for x in (-.88,.21,1.29):
            g.box(x,-.162,1.94,.086,.093,1.45,STEEL)
        g.box(.2,-.161,2.51,3.25,.04,.037,0,light=lamp)
    else:
        g.box(0,-.09,2.05,2.75,.07,1.57,tone(g.wall,.91))
        for s in SIDES:
            g.box(s*1.45,-.097,2,.09,.13,1.91,g.stripe)
        g.box(.83,-.124,1.61,.72,.08,.28,BLACK)
        for q in range(4):
            g.box(.59+q*.16,-.18,1.61,.089,.056,.084,0,light=lamp if q==1 else 1)
    with g.at(cut=1):
        g.box(0,.35,5.85,5,.70,4.9,tone(g.wall,.9))
        g.box(-2.39,-.08,5.85,.21,.27,4.9,IRON)
        g.box(0,-.10,4.19,4.26,.28,.48,BLACK)
        g.box(0,-.255,4.14,3.33,.038,.125,0,light=lamp)
        g.box(0,-.09,7.54,5,.24,.68,IRON)
        if g.mid==17:
            g.box(0,.18,8.38,4.94,1.02,.16,STEEL)
            g.box(0,-.05,7.02,5,.26,.23,g.accent)


def walls(g):
    for s in SIDES:
        for j in range(g.span//5):
            with g.at(j*5+2.5,16*s,yaw=0 if s==1 else 180):
                wall_bay(g,j+g.i+(s==1),5 if g.mid==18 else 3 if g.mid==21 else 6)
    if g.i in (0,11):
        with g.at(-2 if g.i==0 else 72,0,yaw=90 if g.i==0 else -90):
            for j in (-15,-10,-5,0,5,10,15):
                with g.at(j):
                    wall_bay(g,j//5,1 if g.mid==17 else 3)
            for s in SIDES:
                g.box(s*16.36,-1.,4.15,.72,2.04,8.3,g.wall,kind='Fixed')
            g.box(0,-.58,2.2,7.2,.92,4.4,IRON,.25,kind='Fixed')
            for s in SIDES:
                g.box(s*1.52,-1.082,1.96,2.98,.11,3.9,g.wall)
                g.box(s*1.52,-1.16,1.76,2.53,.08,2.92,tone(g.wall,1.25))
                g.box(s*1.52,-1.2,2.3,2.33,.08,.26,BLACK)
                g.box(s*1.52,-1.25,2.3,2.21,.042,.076,0,light=1)
            g.box(0,-1.12,4.12,6.54,.34,.19,BLACK)


def cargo(g, x, y, d=1.40, w=1.93, h=1.23, yaw=0):
    """Vaultable locking case. The wear strip and clasps stay inside the hull."""
    with g.at(x,y,yaw=yaw):
        g.solid(0,0,h/2,d,w,h,'LowObstacle')
        paint = g.rng.choice((g.accent,g.wall,STEEL,g.tile))
        g.box(0,0,h*.48,d-.09,w-.09,h*.89,paint,.116)
        for z in (.105,h-.11):
            g.box(0,0,z,d,w,.195,IRON,.107)
        g.panel(0,0,h-.006,d-.17,w-.17,BLACK,.087)
        g.panel(0,0,h,d-.29,w-.29,tone(paint,1.19),.14)
        for s in SIDES:
            g.box(0,s*w*.31,h/2,d-.01,.117,h,STEEL)
            g.box(-d/2,s*w*.31,h-.19,.041,.17,.22,RUBBER)
        g.box(-d/2,0,h*.63,.047,.57,.17,BLACK)
        g.box(-d/2-.025,0,h*.63,.029,.28,.05,0,light=2)
        striped(g,-.15,0,h+.006,.43,.48,3,g.stripe,.34)


def crossed(g):
    pitch = degrees(atan2(4.5,9))
    length = hypot(4.5,9)
    for x in (17.3,32.7):
        for s in SIDES:
            y = s*2.45
            g.box(x,y,2.1,.55,.46,4.20,IRON,.069,kind='DeckSupport')
            for z in (.22,3.87):
                g.box(x,y,z,.64,.50,.36,STEEL,.055)
            g.box(x,y+s*.236,2.51,.133,.029,1.69,0,light=3)
    with g.at(cut=2):
        g.box(25,0,4.375,18,5.4,.25,IRON,kind='RaisedDeck')
        for q in range(12):
            cx = 16.75+1.5*q
            for s in SIDES:
                g.panel(cx,s*1.31,4.504,1.478,2.56,tone(g.tile,1.12 if q%3 else .98),.085)
                g.panel(cx,s*2.44,4.512,1.38,.115,g.stripe)
                g.panel(cx,s*2.08,4.514,1.1,.16,RUBBER)
            if q%4==0:
                chevron(g,cx,0,4.515,IVORY)
        for s in SIDES:
            y = 2.69*s
            # Open edges along the centre to permit jumps to either bank.
            for x in (17.75,32.25):
                for off in (-1.66,1.66):
                    g.box(x+off,y,4.98,.11,.09,.96,STEEL)
                g.box(x,y,5.45,3.43,.107,.099,g.stripe)
                g.box(x,y,4.95,3.43,.074,.071,IRON)
            g.box(25,y,4.32,18,.095,.086,0,light=3)
        for centre, angle in ((11.5,pitch),(38.5,-pitch)):
            c, s = cos(radians(angle)), sin(radians(angle))
            g.box(centre+s*.125,0,2.25-c*.125,length+.003,5.4,.25,STEEL,
                  kind='RaisedDeck',pitch=angle)
            for q in range(14):
                delta = length*((q+.5)/14-.5)
                x, z = centre+delta*c, 2.25+delta*s
                g.box(x,0,z,length/14-.013,4.88,.021,tone(g.tile,1.22),pitch=angle)
                for sign in SIDES:
                    g.box(x,sign*2.51,z,length/14-.054,.106,.031,
                          g.stripe if q%3 else 0,light=0 if q%3 else 5,pitch=angle)
                    if q%3==1:
                        g.box(x,sign*.77,z,length/14-.19,.104,.037,IVORY,pitch=angle)
    for s in SIDES:
        for x in (5.8,44.2):
            striped(g,x,s*2.18,.03,1.33,.86,5,g.stripe)
        g.box(25,s*7.6,1.91,2.2,1.34,3.82,g.wall,.15,kind='Fixed')
        g.box(25,s*7.6,.38,2.4,1.44,.72,IRON,.19)
        g.box(25,s*7.6,3.74,2.34,1.45,.25,STEEL,.19)
        g.box(25,s*6.92,2.12,1.86,.10,1.97,RUBBER)
        for t in range(8):
            g.box(25,s*6.855,1.34+t*.22,1.66,.102,.088,STEEL)
        g.box(25,s*6.84,3.29,1.62,.06,.076,0,light=3)
        cargo(g,35.6,7.7*s,1.68,1.93,1.25,s*9)
        cargo(g,8.7,7.85*s,1.33,1.88,1.03,-s*14)


def kit(g):
    light_field(g)
    floor(g)
    walls(g)
    facades(g)
    circuit_lines(g)
    if g.i in BRIDGES:
        crossed(g)
    elif g.i in HEROES:
        cargo(g,9.8,-6.84,1.78,1.67,1.16,11)
        cargo(g,38.2,6.84,1.5,1.89,1.24,-18)
    elif g.i==11:
        for s in SIDES:
            for x,y in ((8,7.2),(21,9.5),(35,8.2),(48,6.24)):
                cargo(g,x,s*y,1.66,2.16,1.2,s*25)
    else:
        for s in SIDES:
            for x,y in ((11,6.67),(34,6.52)):
                cargo(g,x,s*y,1.39,1.88,1.2,s*27)
        # Staggered separation creates real left/right decisions at the
        # service connectors. Offsets preserve the centre datum and door run.
        for x,s in ((14,1),(24,-1),(39,1)):
            with g.at(x,s*2.22,yaw=s*16):
                g.box(0,0,1.7,.64,2.93,3.4,g.wall,.146,kind='Fixed')
                g.box(0,0,.29,.74,3.04,.58,IRON,.125)
                g.box(0,0,3.36,.69,3.05,.146,STEEL,.125)
                for t in SIDES:
                    g.box(t*.329,0,2.22,.037,2.27,.45,RUBBER)
                    g.box(t*.355,0,2.22,.031,1.93,.079,0,light=5)
                    g.box(0,t*1.29,1.88,.69,.109,2.8,g.stripe)



def fittings(g):
    """Small-scale visual identity at foot level for close cameras.

    Only horizontal details, no invisible blocking shapes. Distance from
    the raised deck lips keeps the dotted access lines readable at both ends.
    """
    m = g.mid
    a = g.i
    hero = a in HEROES

    def hatch(x,y,d,w,sign,vent=False):
        with g.at(x,y,yaw=180 if sign<0 else 0):
            g.panel(0,0,.023,d,w,RUBBER,.211)
            g.panel(0,0,.027,d-.121,w-.121,STEEL,.166)
            g.panel(0,0,.031,d-.184,w-.19,IRON,.156)
            if vent:
                for q in range(10):
                    px=(q-4.5)*(d-.5)/10
                    g.panel(px,0,.039,.096,w-.45,BLACK,.027)
                    g.panel(px-.049,0,.041,.016,w-.54,NICKEL)
            else:
                g.panel(0,0,.037,d-.39,w-.39,g.tile,.171)
                g.panel(.283,.148,.043,.639,.707,tone(g.tile,.71),.079)
                g.panel(.283,.148,.047,.414,.522,BLACK,.056)
                g.panel(.213,.148,.055,.148,.388,STEEL,.034)
                g.panel(-d*.31,0,.048,.367,w-.701,g.wall,.058)
                for q in range(4):
                    g.panel(-d*.31,(q-1.5)*.216,.054,.215,.119,BRASS)
            for s in SIDES:
                for t in SIDES:
                    g.panel((d/2-.174)*s,(w/2-.201)*t,.05,.083,.086,NICKEL)

    for s in SIDES:
        off = (a+s)%3
        if not hero or m in (17,18):
            hatch(9.8+off*1.11,4.81*s,2.1,1.32,s,True)
            hatch(39+off*.65,5.67*s,1.93,1.67,s)
        # Flush service controls and a repeating border for doors and lifts.
        for x in (2.03,47.55):
            with g.at(x,6.83*s,yaw=0 if s==1 else 180):
                g.panel(0,0,.042,.742,1.107,BLACK,.107)
                g.panel(0,.15,.048,.54,.641,g.wall,.055)
                g.panel(.067,-.257,.05,.28,.085,0,light=3 if m!=17 else 1)
                for q in range(3):
                    g.panel((q-1)*.142,.15,.056,.069,.495,NICKEL)
        # Service wayfinding along the margins.
        if m==17:
            for x in range(2,50,5):
                g.panel(x,3.9*s,.018,1.54,.085,tone(IVORY,.76))
                g.panel(x-.72,3.69*s,.018,.105,.43,tone(IVORY,.76))
            for x in (6.14,40.86):
                with g.at(x,1.18*s):
                    for q in range(5):
                        g.panel(0,(q-2)*.436,.032,.25,.083,tone(g.stripe,.84))
            for x in (16.71,34.21):
                with g.at(x,6.39*s):
                    g.panel(0,0,.026,1.28,1.48,IRON,.145)
                    g.panel(0,0,.031,.987,1.24,BLACK,.132)
                    for q in range(7):
                        g.panel((q-3)*.131,0,.035,.071,1.026,STEEL)
        if m==18:
            # Sintered hex tiles in the central spine, accent stripes on the
            # opposite thresholds and a tramline to the triage station.
            for x in range(5,48,7):
                xx = x+1.31*(s>0)
                for q in range(3):
                    px, py = xx+q*.846, s*(3.46+.47*(q==1))
                    g.arc(px,py,.023,.55,.046,tone(g.wall,1.15),6)
                g.panel(xx,.94*s,.017,5.3,.047,BRASS)
                g.panel(xx-2.37,1.03*s,.022,.49,.15,g.accent)
            for x in (16,30,44):
                g.panel(x,s*6.86,.039,2.87,.31,IRON,.087)
                g.panel(x,s*6.86,.046,2.31,.064,0,light=5 if s>0 else 3)
            if hero:
                hatch(25+2*s,5.58*s,2.74,2.34,s,True)
                g.panel(19,1.67*s,.026,.87,.87,tone(g.wall,1.1),.18)
                g.panel(19,1.67*s,.035,.629,.169,IVORY)
                g.panel(19,1.67*s,.036,.164,.617,IVORY)
        if m==19:
            for x in (5,8,42,45):
                g.panel(x,s*2.15,.023,.19,1.77,NICKEL)
                g.panel(x+.115,s*2.15,.02,.068,1.64,IRON)
            if hero:
                for x in (15,37):
                    for j in range(2):
                        g.arc(x,3*s,.032,.477-j*.166,.067,IRON,14)
                    g.panel(x,s*3,.041,.28,.08,BRASS)
                for r in (5.66,6.04):
                    g.arc(26,0,.02,r,.037,IRON,24,start=0 if s==1 else 180,sweep=180)
                # Raised cable saddles and grounded coils near the pylons.
                for side in SIDES:
                    dx = side*5.8
                    g.wire([(26+dx,s*7.5,.071),(26+dx,s*8.83,.061),(26+dx+side*1.3,s*9.51,.059),
                            (26+dx+side*2.6,s*9.17,.071),(26+dx+side*2.86,s*7.68,.058),
                            (26+dx+side*1.26,s*7.42,.061)],.052,IRON,7)
        if m==20:
            for x in range(5,50,5):
                g.panel(x,s*3.18,.024,4.73,.065,STEEL)
                g.panel(x,s*6.39,.024,4.73,.066,STEEL)
                for t in SIDES:
                    g.panel(x+2.18*t,s*3.18,.028,.206,.104,NICKEL)
                g.panel(x+.45,s*6.39,.033,.171,.09,0,light=6)
            for x in (11,21,34,41):
                with g.at(x,4.754*s):
                    g.panel(0,0,.027,.692,.692,tone(g.accent,.75),.101)
                    g.panel(0,0,.036,.557,.142,NICKEL)
                    g.panel(0,0,.037,.141,.56,NICKEL)
        if m==21:
            for x in (6,17,26,35,47):
                with g.at(x,3.04*s,yaw=90):
                    g.panel(0,0,.023,.871,.871,IRON,.203)
                    g.arc(0,0,.027,.339,.071,BRASS,8)
                    g.panel(0,0,.031,.311,.078,0,light=3)
            for x in (12,22,32,42):
                g.panel(x,1.94*s,.024,2.69,.097,IRON)
                for j in range(4):
                    g.panel(x-.88+j*.57,1.94*s,.031,.143,.139,NICKEL)



def facades(g):
    """Continue the service hull behind each cutaway edge.

    The gantry outside the play volume has no collision. The horizontal
    service trenches mask the former horizon when an oblique camera crosses
    the tactical wall cutoff. Luminous slots echo the nearest district.
    """
    deck = tone(g.wall,.62)
    trim = tone(g.tile,.79)
    lamp = (1,5,6,3,3)[g.mid-17]
    for s in SIDES:
        with g.at(g.span*.5,s*16.72,yaw=0 if s==1 else 180):
            a=g.span*.5
            g.panel(0,20,-2.36,g.span+.04,40.4,tone(BLACK,.68))
            g.panel(0,.52,1.04,g.span+.05,1.17,deck)
            g.box(0,1.19,.28,g.span,.18,2.1,IRON)
            g.box(0,5.63,-.381,g.span,8.03,1.57,deck)
            g.box(0,10.48,1.13,g.span,1.52,4.6,RUBBER)
            g.box(0,14.4,1.33,g.span,6.65,5.38,tone(IRON,.73))
            g.box(0,21.,.31,g.span,7.19,7.24,tone(IRON,.63))
            g.box(0,29,1.10,g.span,9.17,8.51,RUBBER)
            for k,(y,z,r) in enumerate(((1.61,1.13,.34),(2.23,1.08,.22),(7.81,.911,.33))):
                g.pipe((-a,y,z),(a,y,z),r,(IRON,trim,deck)[k],8,cap=False)
            for j in range(g.span//5):
                x = -a+j*5+2.5
                t = (g.i+j+(s<0)+g.mid)%5
                g.box(x,1.84,1.14,.236,1.39,.87,deck,.09)
                g.panel(x,1.84,1.59,.094,1.19,trim)
                g.panel(x,5.22,.422,4.84,3.54,RUBBER,.25)
                g.panel(x,5.22,.428,4.57,3.31,tone(g.wall,.84),.23)
                g.box(x,10.41,3.47,4.72,1.61,.39,deck,.18)
                g.box(x,9.72,2.64,4.66,.35,.581,BLACK)
                g.box(x,9.51,2.64,3.77,.079,.063,0,light=lamp)
                if t in (0,3):
                    g.box(x,4.54,1.26,3.23,2.86,1.68,deck,.24)
                    g.panel(x,4.54,2.11,2.88,2.42,BLACK,.17)
                    for q in range(7):
                        g.panel(x+(q-3)*.365,4.54,2.127,.211,2.26,IRON)
                    for k in SIDES:
                        g.box(x+1.178*k,3.1,1.46,.24,.13,.98,STEEL)
                elif t==1:
                    g.cyl(x,4.87,1.02,1.77,1.23,RUBBER,12)
                    g.cyl(x,4.87,1.67,1.62,.36,IRON,12)
                    g.arc(x,4.87,1.87,1.24,.123,deck,12)
                    g.cyl(x,4.87,1.94,.76,.14,deck,12)
                    for q in range(8):
                        with g.at(x,4.87,1.895,q*45):
                            g.panel(1.11,0,0,.49,.21,BLACK,.059)
                elif t==2:
                    g.box(x,3.91,.73,1.73,1.98,.65,deck,.19)
                    for k in (-.64,0,.64):
                        g.box(x+k,3.91,1.08,.109,1.71,.12,IRON)
                    g.box(x,3.03,1.67,.147,.147,1.37,IRON)
                    g.box(x,3.03,2.46,.203,.203,.27,0,light=lamp)
                else:
                    g.panel(x,5.28,.431,4.35,2.57,BLACK,.16)
                    for k in range(5):
                        g.panel(x,5.28+(k-2)*.438,.435,3.92,.17,IRON)
                g.box(x,13.2,4.5,4.63,3.2,2.23+t*.7,tone(g.wall,.50),.15)
                for k in range(t):
                    g.box(x,11.56,4.25+.57*k,3.85,.109,.089,trim if k else BLACK)
                g.box(x,20.87,6.33,4.91,4.32,4.96+1.03*t,tone(BLACK,1.35),.31)
                if j%2==1:
                    g.box(x,19.01,8.02,.52,1.,9.1,deck)
                    g.box(x,19.01,12.68,.37,.38,.27,0,light=1)
    if g.i in (0,11):
        with g.at(-2.71 if g.i==0 else 72.71,0,yaw=90 if g.i==0 else -90):
            g.box(0,5.0,-.71,95,10,2.71,deck)
            g.box(0,12.94,1.2,95,5.88,5.19,RUBBER)
            for x in range(-40,41,5):
                g.box(x,5.2,.92,4.75,8.,1.,IRON,.37)
                g.panel(x,5.2,1.44,4.1,6.76,deck,.31)
                g.box(x,9.91,2.23,4.28,.26,.11,0,light=lamp)



def service_cell(g,j,k):
    """Select whole tiles instead of drawing a flat grill over solid metal."""
    period = g.i%3
    if g.mid==18:
        return (j in (7+period,16+period,22) and k in (-2,-1,0,1)) or (
                j==12 and k in (0,-1))
    if g.mid==21:
        return (j in (7,11,14,18) and k in (-1,0)) or (
                j in (11,12) and k in (-4,3))
    if g.mid==17:
        return j in (7,14) and k in (-2,-1,0,1)
    if g.mid==19:
        return j in (5,15) and k in (-2,-1,0,1)
    return j in (7,13,18) and k in (-4,-3,2,3)


def grating(g,x,y,d):
    with g.at(x,y):
        # Exposed recess in subdeck. Hatches walk exactly level with the rest
        # of the room and have slotted support bars over insulated cable lines.
        g.panel(0,0,-.092,d-.01,1.99,0x0B121C)
        for s in SIDES:
            g.box(0,s*.931,-.041,d-.041,.119,.084,STEEL)
            g.box((d*.5-.103)*s,0,-.042,.175,1.782,.084,IRON)
            g.panel((d*.5-.149)*s,0,.003,.055,1.678,NICKEL)
            g.box(s*.393,0,-.066,.084,1.85,.052,TEAL if s==1 else BRASS)
            g.box(0,s*.451,-.058,d-.159,.061,.061,RUBBER)
            for t in SIDES:
                g.panel((d*.5-.241)*s,.937*t,.009,.088,.074,BLACK)
                g.panel((d*.5-.241)*s,.937*t,.012,.054,.043,STEEL)
        for t in range(10):
            # A lip catching the overhead lights, two dark walls and no bottom:
            # the open strips are really cut through to the lower cable tray.
            xx = (t-4.5)*(d-.419)*.1
            g.panel(xx,0,0,.093,1.79,tone(g.tile,.89))
            g.panel(xx-.032,0,.002,.023,1.607,NICKEL)
            for side in SIDES:
                x1=xx+.0465*side
                g.face([(x1,-.893*side,-.066),(x1,.893*side,-.066),
                        (x1,.893*side,0),(x1,-.893*side,0)],IRON)
        g.panel(0,0,.003,d-.416,.072,IRON)
        g.panel(0,0,.007,d-.653,.025,STEEL)


def circuit_lines(g):
    """Readable wayfinding for each wing, including scuffs at traffic crossings."""
    from random import Random
    m = g.mid
    # Keep visual wear independent of room layout and guard choices.
    rng = Random(4968*g.mid+g.i)
    def worn(x,y,span,c,stroke=.166):
        with g.at(x,y):
            g.panel(0,0,.027,stroke,span,tone(c,.87))
            # Short edge chips and isolated scuffs. Broken fragments are
            # muted rather than glowing, and never written over a decal atlas.
            for _ in range(round(5*span)):
                s = rng.choice(SIDES)
                xx = s*rng.uniform(stroke*.24,stroke*.48)
                yy = rng.uniform(-.476,.476)*span
                r = rng.uniform(.033,.099)
                cut = rng.uniform(.016,stroke*.43)
                g.face([(xx-cut,yy,.031),(xx+.03,yy-r,.031),
                        (xx+cut*.75,yy+r*.62,.031)],tone(g.tile,.84))
            for _ in range(round(span)):
                with g.at(rng.uniform(-.03,.03),rng.uniform(-.44,.44)*span,yaw=rng.choice((-21,26,38))):
                    g.panel(0,0,.032,.019,rng.uniform(.134,.26),IRON)
    def tracks(path):
        # Flush opto-copper pair. Mitered bends and mechanical end fittings
        # make these usable navigation cues at both camera distances.
        for dy,c in ((-.047,RUBBER),(.047,TEAL if m in (18,21) else BRASS)):
            g.wire([(x,y+dy,.039) for x,y in path],.025,c,5)
        for x,y in (path[0],path[-1]):
            g.box(x,y,.046,.53,.346,.086,RUBBER,.075)
            g.panel(x,y,.092,.391,.226,STEEL,.045)
            g.panel(x,y,.098,.279,.133,IRON,.038)
            for sign in SIDES:
                g.panel(x+.08*sign,y,.102,.056,.073,TEAL if m!=17 else BRASS)
    def socket(x,y,r):
        g.arc(x,y,.036,r,.116,RUBBER,12)
        g.arc(x,y,.041,r-.058,.034,NICKEL,12)
        g.arc(x,y,.047,r-.15,.118,IRON,12)
        g.panel(x,y,.066,.296,.073,BRASS)
        for a in range(0,360,90):
            with g.at(x,y,0,a):
                g.panel(r-.169,0,.053,.107,.079,STEEL)
    # Lands outside the raised intersections as well as the final atria.
    for s in SIDES:
        with g.at(yaw=0):
            if m==17:
                for x in (4.11,21.5,39.76):
                    worn(x,s*2.35,3.04,g.stripe,.164)
                    worn(x+.384,s*2.35,3.04,NICKEL,.095)
                tracks([(11.21,s*2.06),(13.51,s*2.06),(14.43,s*3),(17.12,s*3)])
                tracks([(26.88,s*2.06),(30.21,s*2.06),(31.41,s*3.25),(33.15,s*3.25)])
                socket(17.91,2.95*s,.48)
                for q in range(3):
                    g.panel(25.71+q*.17,1.56*s,.027,.059,.71,NICKEL)
                    g.panel(25.71+q*.17,1.09*s,.027,.059,.117,BRASS)
            elif m==18:
                for x in (5.62,21.24,29.42,42.71):
                    worn(x,s*2.82,3.07,g.stripe,.169)
                    worn(x+.29,s*2.82,3.07,NICKEL,.082)
                tracks([(5.41,s*6.01),(7.22,s*6.01),(9.42,s*3.78),
                        (12.52,s*3.78),(13.56,s*2.71),(16.52,s*2.71)])
                tracks([(20.19,s*7.33),(21.67,s*7.33),(24.89,s*4.12),(28.13,s*4.12),
                        (29.22,s*3.04),(33.2,s*3.04),(34.71,s*4.56)])
                tracks([(36.09,s*2.38),(40.21,s*2.38),(41.34,s*3.52),
                        (44.93,s*3.52),(46.41,s*4.97)])
                for x,y in ((11.68,1.71),(22.55,2.13),(37.71,1.47)):
                    socket(x,y*s,.456)
                    for q in range(4):
                        g.panel(x-.369+.24*q,s*(y+.72),.048,.13,.087,IRON)
            elif m==19:
                for x in (6.6,15.95,37.88,44.47):
                    worn(x,s*2.24,2.56,NICKEL,.107)
                tracks([(5.43,5.13*s),(9.09,5.13*s),(10.89,3.33*s),(12.47,3.33*s)])
                tracks([(38.77,3.33*s),(41.24,3.33*s),(42.98,5.13*s),(44.25,5.13*s)])
                if g.i in HEROES:
                    socket(26,7.63*s,.774)
                    for q in range(6):
                        g.panel(26+(q-2.5)*.216,s*8.77,.029,.127,.316,BRASS)
            elif m==20:
                for x in (8.72,17.92,32.11,43.59):
                    worn(x,s*4.88,2.21,NICKEL,.148)
                    worn(x+.31,s*4.88,2.21,g.accent,.169)
                tracks([(10.26,3.58*s),(11.79,3.58*s),(13.96,5.71*s),
                        (16.71,5.71*s),(18.46,7.46*s)])
                tracks([(29.36,5.63*s),(31.76,5.63*s),(33.63,3.77*s),
                        (37.61,3.77*s),(40.84,7.03*s)])
            elif m==21:
                for x in (9.13,18.42,24.26,31.16,39.34):
                    worn(x,s*2.53,2.16,IRON,.109)
                    worn(x+.276,s*2.53,2.16,BRASS,.161)
                tracks([(5.94,1.81*s),(9.99,1.81*s),(12.95,4.78*s),
                        (14.84,4.78*s),(16.1,3.54*s)])
                tracks([(18.31,7*s),(15.72,7*s),(14.86,7.92*s),(12.06,7.92*s)])
                tracks([(24.68,2.1*s),(27.92,2.1*s),(29.98,4.19*s),(32.11,4.19*s)])
                tracks([(33.82,7*s),(35.42,7*s),(37.66,4.74*s),(42.46,4.74*s)])
                tracks([(42.53,5.38*s),(44.98,5.38*s),(47.42,2.95*s)])
                socket(12.56,s*2.16,.504)
                socket(25.96,s*5.61,.693)
                socket(38.59,s*2.52,.514)
                for t in (-1,1):
                    for q in range(4):
                        g.panel(25.52+.282*q,s*(5.61+t*1.05),.036,.166,.237,IRON)
    if g.i==11:
        for s in SIDES:
            for x in (52.19,68.21):
                worn(x,s*3.27,5.14,NICKEL,.157)
            tracks([(52.71,5.46*s),(54.26,5.46*s),(55.87,7.07*s),
                    (64.24,7.07*s),(65.72,5.59*s),(67.12,5.59*s)])
