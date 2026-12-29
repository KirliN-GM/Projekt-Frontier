"""Hand-authored room fittings for each wing of the colony."""
from math import sin, cos, radians, atan2, degrees, hypot
from VoyageMesh import (BLACK, RUBBER, IRON, STEEL, NICKEL, IVORY, BRASS, RUST, TEAL, GLASS,
                        BLOOD, LAMP, tone, X, Y, Z, circle)
from VoyageStation import SIDES, cargo, striped, digits, chevron
from VoyageManifest import HEROES, BRIDGES


def bank(g, x, s, width, length, h, color):
    # Cutaway strips reveal the island rooms on a tactical camera.
    g.solid(x,s,h/2,width,length,h)
    g.box(x,s,.17,width+.036,length+.036,.34,IRON,.061)
    g.box(x,s,1.18,width,length,1.70,color,.046)
    g.box(x,s,2.025,width+.03,length+.03,.115,STEEL,.045)
    g.box(x,s,2.086,width-.068,length-.068,.028,RUBBER,.048)
    with g.at(cut=1):
        g.box(x,s,(h+2.10)/2,width,length,h-2.10,tone(color,1.09),.06)
        g.box(x,s,h-.22,width+.041,length+.041,.23,IRON,.071)


def screen(g, x, y, z, width=1.6, lamp=3):
    with g.at(x,y,z):
        g.box(0,0,0,.146,width,.56*width,BLACK,.035)
        g.box(-.082,0,0,.031,width-.074,.56*width-.077,GLASS)
        for k in range(7):
            a = g.rng.uniform(.09,.36)
            g.box(-.104,width*(k*.074-.39),width*(a/2-.186),.019,.043*width,width*a,
                  TEAL,light=lamp if k in (3,5) else 0)
        for k in range(4):
            g.box(-.108,.28*width,(k*.076-.054)*width,.013,
                  (.27-.032*k)*width,.014*width,0,light=lamp)


def cover_plate(g, x, y, d, w, color):
    g.panel(x,y,.017,d,w,BLACK,.26)
    g.panel(x,y,.022,d-.16,w-.16,color,.21)
    for s in SIDES:
        g.panel(x,y+s*(w/2-.19),.028,d-.9,.049,NICKEL)
        for t in SIDES:
            g.panel(x+t*(d/2-.26),y+s*(w/2-.39),.029,.11,.14,IRON,.036)


def lamp_stand(g, x, y, lamp):
    g.solid(x,y,1.16,.46,.46,2.32)
    g.cyl(x,y,.18,.235,.36,IRON,8)
    g.cyl(x,y,1.095,.071,1.57,STEEL,8)
    g.cyl(x,y,1.86,.24,.14,BLACK,8)
    g.cyl(x,y,2.081,.19,.334,0,8,lamp)
    g.cyl(x,y,2.30,.228,.12,IRON,8)


def pipe_run(g, x0, x1, s, radius=.72):
    """Dog-leg piping with isolating clamps, inspection caps and stripes."""
    v = s*12.44
    color = g.accent if g.mid==17 else g.wall
    path = [(x0,s*16,1.40),(x0,s*14.05,1.40),(x0+1.6,v,1.4),
            (x1-1.6,v,1.4),(x1,s*14.05,1.40),(x1,s*16,1.40)]
    g.wire(path,radius,color,14)
    d = x1-x0
    g.solid((x1+x0)/2,v,1.12,d-2.12,radius*2+.18,2.24)
    for x,sign in ((x0,1),(x1,-1)):
        with g.at(x,s*14.79):
            g.solid(0,0,1.16,radius*2+.2,2.25,2.32)
            g.pipe((0,-.28,1.4),(0,.28,1.4),radius+.11,IRON,14)
            for k in (-.26,.26):
                g.pipe((0,k-.05,1.4),(0,k+.05,1.4),radius+.153,STEEL,14)
        with g.at(x+.71*sign,s*13.34,yaw=-45*s*sign):
            g.solid(0,0,1.07,2.11,2*radius+.15,2.14)
            for k in (-.5,.5):
                g.pipe((k-.13,0,1.4),(k+.13,0,1.4),radius+.091,IRON,14)
    for k in range(2,round(d)-2,4):
        x = x0+k+.23
        g.box(x,v,.459,.62,radius*2.35,.918,IRON,.077)
        g.pipe((x-.27,v,1.4),(x+.27,v,1.4),radius+.131,IRON,14)
        for b in (-.248,.248):
            g.pipe((x+b-.062,v,1.4),(x+b+.062,v,1.4),radius+.17,STEEL,14)
        g.box(x,v,1.4+radius+.135,.31,.68,.092,BLACK)
        g.box(x,v,1.4+radius+.194,.163,.50,.042,0,light=5 if k%8==2 else 1)
    g.wire([(x,y-s*.08,2.4) for x,y,z in path],.102,BRASS,8)
    g.wire([(x,y+s*.29,2.37) for x,y,z in path],.107,STEEL,8)


def fuel_store(g, x, y, r=3.0, beacon=True):
    # Two intersecting boxes follow the footprint without invisible corners.
    g.solid(x,y,3.2,r*2,r*1.52,6.4)
    g.solid(x,y,3.2,r*1.52,r*2,6.4)
    paint = 0x783543 if x<35 else 0x8B4245
    for z, rad, h, color in ((.27,1.03,.54,BLACK),(.62,1,.20,STEEL),
                            (2.59,.964,3.74,paint),(4.47,1,.22,IRON)):
        g.cyl(x,y,z,r*rad,h,color,36)
    for z,rad,h,c in ((1.16,.977,.12,IRON),(1.24,.975,.044,STEEL),
                      (3.77,.981,.156,RUBBER),(3.886,.979,.072,NICKEL)):
        g.cyl(x,y,z,r*rad,h,c,36)
    for i,(c,s) in enumerate(circle(16)[:-1]):
        with g.at(x+c*r*.964,y+s*r*.964,yaw=i*22.5):
            g.box(0,0,2.56,.082,.057,3.68,tone(g.accent,.68))
            g.box(.039,0,.39,.166,.22,.59,IRON)
            if i%4==0:
                g.box(.036,.4,2.82,.07,.63,1.23,BRASS)
                g.box(.077,.4,2.84,.041,.44,.777,RUBBER)
                for q in range(4):
                    g.box(.122,.4,2.56+q*.17,.05,.33,.041,0,light=1 if q==3 else 5)
    with g.at(cut=0 if beacon else 1):
        g.cyl(x,y,5.08,r*.97,1.01,paint,36)
        g.cyl(x,y,5.62,r*.99,.20,IRON,36)
        g.cyl(x,y,5.99,r*.973,.54,tone(paint,1.17),36,taper=r*.47)
        g.cyl(x,y,6.34,r*.47,.19,IRON,24)
        g.cyl(x,y,6.45,r*.36,.08,STEEL,20)
        g.cyl(x,y,6.51,r*.23,.08,RUBBER,16)
        if beacon:
            g.cyl(x,y,6.61,.39,.139,IRON)
            g.cyl(x,y,6.76,.18,.16,RUST)
            for j in range(12):
                with g.at(x,y,0,30*j):
                    g.box(2.175,0,6.014,1.642,.094,.084,IRON,pitch=-19.69)
                    g.box(2.175,.017,6.061,1.604,.026,.033,STEEL,pitch=-19.69)
                    g.cyl(1.194,0,6.48,.078,.093,NICKEL,6)
                    g.box(2.93,0,5.08,.087,.092,.889,IRON)
                    for z in (4.72,5.49):
                        g.box(2.92,0,z,.096,.23,.074,STEEL)
                    if j%3==0:
                        g.box(2.929,.46,5.13,.089,.581,.23,BLACK)
                        g.box(2.989,.46,5.13,.038,.391,.083,0,light=1)
            for angle in (215,304):
                with g.at(x,y,0,angle):
                    for s in SIDES:
                        g.box(3.018,s*.34,2.95,.072,.062,5.18,STEEL)
                    for j in range(14):
                        g.box(3.03,0,.49+j*.369,.084,.701,.06,IRON)
            with g.at(x,y,0,265 if x<35 else 200):
                g.wire([(3.12,.21,.057),(3.12,.21,1.43),(3.08,.61,1.82),
                        (3.06,.61,4.14),(3.036,.14,4.65),(2.84,.14,4.65)],.095,STEEL,8)
                for k in (2.14,3.16,4.01):
                    g.box(3.06,.61,k,.263,.322,.127,IRON)
                    g.box(3.21,.61,k,.067,.196,.084,BRASS)
                g.box(2.94,-.24,2.826,.081,.922,.512,IVORY)
                for j in range(5):
                    g.box(2.986,-.486+.119*j,2.83,.023,.042,.316,BLACK)
            for j in range(2):
                g.wire([(2.883*c+x,2.883*s+y,6.07+j*.274)
                        for c,s in circle(24,7,345)],.033,STEEL,5)
            for c,s in circle(12,7,345):
                g.cyl(x+2.883*c,y+2.883*s,6.02,.049,.65,IRON,6)
        for k in range(4):
            g.arc(x,y,6.443,r*.445,.052,NICKEL,8,start=k*90+6,sweep=76)
    # Detail also retained when the camera hides the conical cap.
    g.arc(x,y,4.59,r*.89,.14,BRASS,24)
    for i in range(8):
        g.arc(x,y,4.594,r*.78,.14,g.accent,3,start=i*45+4,sweep=37)
    g.cyl(x,y,4.65,r*.37,.12,STEEL)


def turbine(g, x, y, spin, color):
    """Cobalt's segmented radial engines mounted horizontally on concrete dolly cradles."""
    with g.at(x,y,yaw=spin):
        g.solid(0,0,1.41,9.43,3.05,2.82)
        cover_plate(g,0,0,10.38,4.24,IRON)
        g.box(0,0,.263,9.41,2.98,.48,BLACK,.32)
        g.pipe((-4.64,0,1.64),(4.51,0,1.64),1.18,color,18)
        for q in (-2.94,-1.47,0,1.47,2.94):
            g.pipe((q-.11,0,1.64),(q+.11,0,1.64),1.26,RUBBER,18)
            g.pipe((q-.045,0,1.64),(q+.045,0,1.64),1.29,STEEL,18)
            g.box(q,0,.42,.46,2.82,.71,STEEL,.09)
        for s in SIDES:
            g.box(0,s*.71,2.63,6.11,.26,.23,BLACK)
            for h in range(12):
                g.box(.46*(h-5.5),s*.71,2.77,.198,.21,.067,STEEL)
            g.box(0,1.17*s,1.71,5.98,.24,.32,IRON)
            g.box(0,1.298*s,1.73,5.27,.065,.09,0,light=5)
        for u,rad,cc in ((-4.58,1.33,RUBBER),(-4.44,1.29,RUST),(-4.17,1.27,IRON),
                          (-3.81,1.28,STEEL),(3.68,1.27,RUBBER),(4.21,1.26,STEEL)):
            g.pipe((u-.062,0,1.64),(u+.062,0,1.64),rad,cc,18)
        for c,s in circle(12)[:-1]:
            g.pipe((-4.686,c*.94,1.64+s*.94),(-4.56,c*.94,1.64+s*.94),.105,0,8,1)
        g.pipe((-4.71,0,1.64),(-4.59,0,1.64),.71,STEEL,16)
        g.pipe((-4.79,0,1.64),(-4.68,0,1.64),.52,BLACK,16)
        for h in (-.22,0,.22):
            g.box(-4.801,0,1.64+h,.036,.68,.065,0,light=1)
        g.box(0,0,2.86,5.76,.79,.146,IRON,.11)
        g.box(0,0,2.95,5.41,.63,.057,STEEL,.076)
        for q in range(14):
            g.panel((q-6.5)*.352,0,2.986,.23,.49,RUBBER)


def dock(g):
    if g.i in HEROES:
        for x in (31,39):
            fuel_store(g,x,11)
        for offset in (-.62,.62):
            g.pipe((31,11+offset,3.61),(39,11+offset,3.61),.28,IRON,14)
            for x in (34.15,35.85):
                g.pipe((x-.1,11+offset,3.61),(x+.1,11+offset,3.61),.34,NICKEL)
        g.box(35,11,3.85,3.03,1.8,.26,IRON,.046)
        for x in range(9):
            g.panel(34.15+.22*x,11,3.984,.1,1.54,STEEL)
        pipe_run(g,13,35,-1)
        turbine(g,8,11,0,g.tile)
        turbine(g,19,11,180 if g.i==3 else 0,BRASS)
        turbine(g,42,-11.89,180,g.wall)
        # Diagonal lines and bollards delineate the marked landing apron.
        g.panel(24,-6.86,.019,3.18,2.93,IRON,.25)
        striped(g,23.12,-6.79,.029,2.33,2.58,4,g.stripe,.28)
        for y in (-7.92,7.92):
            for x in (5,47):
                lamp_stand(g,x,y,1)
        for x,y in ((6.2,-11.7),(25,9.1),(46.5,12.4)):
            cargo(g,x,y,1.48,1.94,1.23,-19 if x<12 else 13)
        # The four fuel courts progress from intact hose reel, to bypass,
        # to isolated leak and a field console at the final shutdown.
        if g.i==0:
            with g.at(4,-13.7):
                g.solid(0,0,.88,2.48,1.66,1.76)
                for x in (-1.02,1.02):
                    g.pipe((x-.11,0,.93),(x+.11,0,.93),.92,STEEL)
                for q in range(8):
                    x=-.82+q*.23
                    g.pipe((x-.101,0,.93),(x+.101,0,.93),.67,RUBBER)
        if g.i in (3,6):
            with g.at(24,12.74):
                g.solid(0,0,.93,1.66,1.66,1.86)
                g.cyl(0,0,.91,.76,1.82,g.accent,12)
                g.cyl(0,0,1.78,.81,.21,STEEL)
                for t in (-.3,.3):
                    g.wire([(0,t,1.86),(0,t,2.63),(1,t,3.45),(3.2,t,3.45),(5.4,t-.55,3.26)],.188,RUST)
        if g.i==9:
            g.box(23,-9.6,.89,1.18,2.3,1.78,IRON,.17,kind='Fixed')
            screen(g,22.4,-9.6,1.1)
    else:
        for s in SIDES:
            if g.i==11:
                for x in (12,29,44):
                    turbine(g,x,12.5*s,180 if s==1 else 0,g.wall if x==12 else g.accent)
                fuel_store(g,57,s*12.4,2.66,False)
            elif (g.i+s)%3==1:
                for x in (12,26,38):
                    turbine(g,x,s*12.55,180 if x==26 else 0,g.accent)
            elif (g.i+s)%3==0:
                pipe_run(g,5,21,s,.81)
                for x in (30,39):
                    fuel_store(g,x,s*12.44,2.6,False)
            else:
                pipe_run(g,9,38,s,.86)
                for x in (4,45):
                    cargo(g,x,12*s,1.8,2.21,1.05,15*s)



def bed(g, x, y, sterile, lamp=5):
    """Ward gurney or residential bunk, headboard along the outer hull."""
    with g.at(x,y):
        length, width = (1.51,2.77) if sterile else (2.12,2.93)
        g.solid(0,0,.62,length,width,1.24,'LowObstacle')
        for s in SIDES:
            for t in SIDES:
                g.box((length*.5-.19)*s,(width*.5-.24)*t,.30,.15,.13,.6,STEEL)
                if sterile:
                    g.pipe(((length*.5-.24)*s,1.14*t,.139),((length*.5-.14)*s,1.14*t,.139),.132,RUBBER,8)
        g.box(0,0,.48,length,width,.21,STEEL if sterile else RUST,.09)
        g.box(0,0,.711,length-.08,width-.09,.26,IVORY,.123)
        g.box(0,-.405,.862,length-.07,width-1.11,.162,TEAL if sterile else g.rng.choice((RUST,TEAL,IRON)),.151)
        g.box(0,-.238,.96,length-.12,.113,.046,STEEL if sterile else BRASS,.037)
        for q in range(3):
            g.box(0,-1.04+q*.17,.958,length-.13,.041,.046,IVORY if sterile else IRON)
        for s in SIDES:
            g.box(s*length*.213,.93,.941,length*.408,.58,.215,NICKEL if sterile else IVORY,.127)
            if sterile:
                g.box(s*length*.486,-.25,.84,.069,1.44,.11,NICKEL)
                for q in SIDES:
                    g.box(s*length*.486,-.25+.64*q,.64,.072,.077,.41,STEEL)
        g.box(0,width/2-.084,.788,length,.154,.88,STEEL if sterile else RUBBER,.046)
        g.box(0,width/2-.179,1.099,length*.56,.045,.044,0,light=lamp)
        if sterile:
            g.box(0,-width/2+.065,.72,length,.13,.59,IRON,.048)
            g.box(0,-width/2-.014,.736,length*.7,.04,.113,IVORY)


def storage(g, x, y, sterile=False):
    with g.at(x,y):
        g.box(0,0,1.27,2.28,1.18,2.54,g.wall,.173,kind='Fixed')
        for s in SIDES:
            c = STEEL if sterile else RUST
            g.box(s*.53,-.565,1.39,.951,.113,2.08,c,.048)
            g.box(s*.53,-.633,1.38,.84,.029,1.94,tone(c,.85))
            g.box(s*.218,-.688,1.12,.084,.093,.438,RUBBER)
            for q in range(4):
                g.box(s*.53,-.661,1.77+q*.125,.53,.031,.047,IRON)
            g.box(.53*s,-.671,.59,.56,.05,.27,BLACK)
            g.box(.53*s,-.701,.59,.34,.029,.048,0,light=2 if sterile else 5)
        g.panel(0,0,2.553,1.91,.73,IRON,.1)
        if not sterile:
            g.panel(0,0,2.559,1.68,.54,RUBBER,.061)
            for q in range(10):
                g.panel(-.684+q*.152,0,2.563,.072,.44,STEEL)
            for s in SIDES:
                # Recessed identifier plates, edge wear, hinges and toe vents.
                g.box(.902*s,-.671,1.42,.046,.026,1.74,BRASS)
                g.box(.618*s,-.661,1.35,.392,.031,.176,IVORY)
                for j in range(5):
                    g.box((.498+.056*j)*s,-.685,1.356,.016,.027,.093,IRON)
                for z in (.714,1.964):
                    g.box(.955*s,-.673,z,.126,.08,.223,IRON)
                    g.box(.955*s,-.721,z,.061,.031,.162,STEEL)
            for j in range(6):
                g.box(-.804+.319*j,-.59,.188,.242,.067,.041,BLACK)


def war_table(g):
    g.solid(24,-11,.53,3.98,2.7,1.06,'LowObstacle')
    cover_plate(g,24,-11,5.63,4.76,tone(g.tile,.88))
    g.box(24,-11,.18,3.87,2.63,.32,IRON,.23)
    g.box(24,-11,.54,3.18,2.07,.62,tone(g.wall,1.14),.29)
    g.box(24,-11,.93,3.98,2.66,.25,NICKEL,.25)
    g.panel(24,-11,1.06,3.78,2.45,RUBBER,.23)
    g.panel(24,-11,1.07,3.57,2.24,GLASS,.17)
    for r in (.19,.51,.89):
        g.arc(24,-11,1.082,r,.022,0,24,3)
    for q in range(7):
        g.panel(24+(q-3)*.51,-11,1.078,.013,2.03,TEAL)
    for q in range(5):
        g.panel(24,-11+(q-2)*.423,1.079,3.29,.013,TEAL)
    for q in range(4):
        g.panel(22.65,-11.22+q*.13,1.082,.27,.059,0,light=3)
    g.panel(25.28,-10.75,1.082,.426,.633,IRON,.08)
    for q in range(5):
        g.panel(25.28,-10.94+q*.088,1.087,.31-q*.031,.037,0,light=2)
    for s in SIDES:
        for t in SIDES:
            g.box(24+1.55*t,-11+s*1.14,.582,.33,.31,.663,IRON,.072)
            g.box(24+1.55*t,-11+s*1.294,.579,.168,.061,.419,STEEL)
            g.panel(24+1.758*t,-11+s*1.121,1.068,.183,.197,IRON,.045)
            g.panel(24+1.758*t,-11+s*1.121,1.075,.061,.077,NICKEL)
        g.box(24,-11+s*1.063,.61,2.24,.107,.52,IRON)
        for j in range(17):
            g.box(23+j*.122,-11+s*1.12,.63,.048,.057,.36,RUBBER)
        g.panel(24,-11+s*1.16,1.075,2.93,.098,STEEL)
        for j in range(11):
            g.panel(22.84+j*.23,-11+s*1.16,1.081,.109,.066,0,light=3 if j<8 else 1)
    g.wire([(25.47,-12.1,.531),(25.93,-12.79,.138),(26.42,-13.21,.084),
            (26.63,-14.53,.08),(26.05,-15.08,.104),(26.05,-15.91,.73)],.071,RUBBER)


def cubicle(g, x, s, width, sterile=False):
    # Offset entrance, cross walls and a dark threshold. No fake sealed doors.
    with g.at(x,12.41*s,yaw=0 if s==1 else 180):
        h = 5.84 if not sterile else 6.62
        a = width*.5
        bank(g,-a+.143,0,.286,6.91,h,g.wall)
        for t in SIDES:
            b = a-2.03
            px = t*(a-b/2)
            bank(g,px,-3.37,b,.31,h,g.wall)
            g.box(t*2.06,-3.37,1.35,.17,.48,2.7,STEEL)
            g.box(t*2.06,-3.643,1.9,.09,.04,.91,0,light=3 if sterile else 5)
            if b>3:
                g.box(px,-3.579,1.316,b-.58,.117,.17,g.accent)
                g.box(px,-3.548,1.046,b-.86,.081,.209,IRON)
                for i in range(5):
                    g.box(px-.39+.19*i,-3.601,1.044,.088,.047,.094,
                          NICKEL if i<4 else 0,light=0 if i<4 else 5)
                for q in SIDES:
                    g.box(px+q*(b*.5-.31),-3.526,1.249,.106,.166,1.445,STEEL)
                    g.box(px+q*(b*.5-.31),-3.621,1.83,.063,.029,.133,RUBBER)
                g.panel(px,-3.37,2.106,b-.91,.177,g.wall,.058)
                for q in SIDES:
                    g.panel(px+q*(b*.5-.274),-3.37,2.105,.142,.135,STEEL,.045)
            g.box(px,-3.59,.671,b-.69,.123,.093,IRON)
        g.panel(0,-3.31,.031,3.91,.68,IRON,.1)
        g.panel(0,-3.31,.039,3.58,.29,STEEL,.057)
        with g.at(cut=1):
            g.box(0,-3.37,4.59,4.1,.36,2.36,g.wall)
            g.box(0,-3.36,3.3,4.2,.53,.31,BLACK)
            g.box(0,-3.36,3.14,2.88,.25,.08,0,light=6 if sterile else 5)
        if width>10:
            with g.at(a-1.67,-1.36,yaw=45):
                g.box(0,0,1.12,.56,3.41,2.24,IRON,.091,kind='Fixed')
                screen(g,-.297,0,1.54,1.71,2 if sterile else 5)
        g.box(-a+.52,-.17,.54,.34,4.71,.86,g.accent,.063,kind='LowObstacle')
        if not sterile:
            for t in SIDES:
                g.box(t*2.08,-3.37,.427,.352,.582,.841,IRON,.054)
                g.box(t*2.08,-3.677,.456,.23,.053,.449,RUBBER)
                g.box(t*2.08,-3.37,2.674,.291,.549,.088,STEEL,.045)
                for k in range(3):
                    g.box(t*2.08,-3.715,.35+.104*k,.147,.031,.035,STEEL)
                g.box(t*2.553,-3.576,1.891,.431,.147,.281,IRON,.04)
                g.box(t*2.553,-3.661,1.889,.32,.034,.165,RUBBER)
                for k in range(4):
                    g.box(t*2.553-.107+k*.071,-3.687,1.892,.037,.022,.092,0,light=3 if k<3 else 5)
            g.wire([(-a+.407,2.83,.19),(-a+.407,-2.61,.192),
                    (-a+.82,-3,.189),(-2.436,-3,.19),(-2.148,-3.19,.626)],.058,RUBBER,6)
            # Sintered bronze kickplate and compact loose tools on the shelf.
            for q in (-1.88,-1.69,1.47,1.67):
                g.panel(-a+.52,q,.982,.229,.101,IRON,.026)
                g.panel(-a+.52,q,.988,.136,.051,BRASS)
            g.panel(-a+.52,.432,.985,.311,.551,STEEL,.067)
            g.panel(-a+.52,.432,.993,.229,.461,GLASS,.047)
            for q in range(3):
                g.panel(-a+.516,.314+q*.091,.999,.161,.044,TEAL)


def lounge(g, width):
    cover_plate(g,0,-.36,width*.54,4.3,0x71463E)
    for s in SIDES:
        g.panel(0,-.36+s*1.72,.035,width*.45,.072,BRASS)
        for t in SIDES:
            with g.at(s*width*.182,-.36+t*1.32,yaw=45):
                g.panel(0,0,.038,.51,.51,BRASS)
                g.panel(0,0,.043,.29,.29,RUST)
        g.box(0,s*1.67,.35,3.62,.85,.67,g.accent,.16,kind='LowObstacle')
        g.box(0,s*1.97,.78,3.61,.26,.65,tone(g.accent,.78),.08)
        for q in range(3):
            g.box((q-1)*1.13,s*1.58,.675,1.08,.61,.163,tone(g.accent,1.29),.076)
    g.solid(0,0,.52,1.65,1.65,1.04,'LowObstacle')
    g.cyl(0,0,.15,.51,.27,IRON)
    g.cyl(0,0,.51,.16,.68,STEEL)
    g.cyl(0,0,.83,.88,.13,BRASS,16)
    g.cyl(0,0,.907,.799,.036,0x836044,16)
    for s in SIDES:
        g.cyl(.48*s,.147,.99,.091,.143,IVORY,8)
    g.panel(-.12,-.36,.951,.415,.31,IVORY)
    g.panel(-.12,-.36,.956,.29,.18,TEAL)
    lamp_stand(g,-width*.30,1.66,5)


def workstation(g, sterile):
    g.box(0,1.76,.46,5.16,1.17,.92,IRON,.14,kind='LowObstacle')
    g.box(0,1.72,.94,5.29,1.24,.105,NICKEL,.084)
    for j in range(4):
        g.box(-1.88+j*1.25,1.15,.47,1.11,.067,.69,g.wall)
        g.box(-1.88+j*1.25,1.087,.66,.48,.085,.057,STEEL)
    for s in SIDES:
        with g.at(1.17*s,1.92,1.51,yaw=90):
            g.box(.061,0,-.17,.119,.182,.77,STEEL)
            screen(g,0,0,0,1.77,3 if sterile else 5)
        g.panel(1.17*s,1.39,1.003,.79,.255,BLACK)
        for q in range(3):
            g.panel(1.17*s,1.31+q*.076,1.009,.61,.036,STEEL)
    for q in range(3):
        g.cyl(-.2+q*.19,1.51,1.153,.069,.31,g.accent if q==1 else IVORY,8)
        g.cyl(-.2+q*.19,1.51,1.308,.061,.041,IRON,8)
    g.solid(.96,-.41,.57,.97,.99,1.14,'LowObstacle')
    g.cyl(.96,-.41,.16,.45,.22,IRON)
    g.cyl(.96,-.41,.49,.092,.52,NICKEL)
    g.cyl(.96,-.41,.68,.44,.155,g.accent)
    g.box(.96,-.833,.921,.76,.135,.44,IRON,.042)


def quarters(g):
    hero = g.i in HEROES
    if hero:
        # Distinct domestic scale and tarnished brass, with the map table on
        # the port bank always tracking the next part of the evacuation.
        war_table(g)
    widths = ([17,14,19] if hero else [13,12,12,13] if g.i in BRIDGES else
              [15,11,14,14,16] if g.i==11 else [17,16,17])
    for s in SIDES:
        origin = 0
        for j,width in enumerate(widths):
            x = origin+width/2
            origin += width
            cubicle(g,x,s,width)
            with g.at(x,s*12.41,yaw=0 if s==1 else 180):
                if hero and j==1 and s==-1:
                    storage(g,-4.57,2.28)
                    storage(g,4.23,2.28)
                    continue
                kind = (j+g.i//2+s)%4
                if kind==0:
                    lounge(g,width)
                elif kind==1:
                    for q in (-2.82,1.36):
                        bed(g,q,1.11,False)
                    lamp_stand(g,-.79,1.92,5)
                    storage(g,4.15,2.22)
                elif kind==2:
                    workstation(g,False)
                    storage(g,-3.84,2.22)
                else:
                    for q in (-3.82,-.96,1.9):
                        storage(g,q,2.22)
                    cargo(g,-2.36,-.76,1.92,1.34,.94,12)
                    lamp_stand(g,2.39,-1.7,5)
        for x in range(7,g.span,13):
            for q in range(6):
                with g.at(x+.43*q,7.14*s,yaw=q*31):
                    g.panel(0,0,.032,.27,.178,IVORY if q%3 else RUST)
                    g.panel(0,0,.039,.181,.083,STEEL)


def ward(g):
    hero = g.i in HEROES
    for s in SIDES:
        for j,x in enumerate(range(6,g.span,12)):
            width = min(12,2*(g.span-x))
            if width<8:
                continue
            cubicle(g,x,s,width,True)
            with g.at(x,s*12.34,yaw=0 if s==1 else 180):
                kind = (j+g.i+s)%5
                if kind in (0,1,3):
                    bed(g,-2.37,1.27,True,2)
                    bed(g,1.14,1.21,True,2)
                    storage(g,3.71,2.27,True)
                    # Medical light bar and IV supports at the head of each bed.
                    for t in (-2.37,1.14):
                        g.box(t,2.84,2.38,1.68,.37,.31,IRON)
                        g.box(t,2.62,2.34,1.33,.096,.11,0,light=6)
                        g.cyl(t+.68,2.19,1.62,.041,1.68,STEEL,8)
                        g.box(t+.5,2.19,2.37,.44,.05,.056,STEEL)
                        g.box(t+.367,2.19,2.14,.239,.14,.356,TEAL,.056)
                        g.wire([(t+.39,2.19,1.96),(t+.53,2.17,1.52),(t+.41,1.54,1)],.014,IVORY,5)
                    if kind==1:
                        g.arc(0,-.69,.035,.92,.54,BLOOD,14,start=23,sweep=247)
                        g.panel(-.18,-.93,.041,.92,.73,BLOOD,.311)
                elif kind==2:
                    workstation(g,True)
                    lamp_stand(g,-3.92,-.61,2)
                else:
                    for q in (-3.67,-1.12,1.43):
                        storage(g,q,2.29,True)
                    for q in range(3):
                        a = -3.72+q*1.03
                        g.solid(a,-.88,.96,.89,.91,1.92)
                        g.cyl(a,-.88,.96,.43,1.92,BRASS,12)
                        g.cyl(a,-.88,1.94,.34,.14,RUBBER,12)
                        for z in (.22,1.36):
                            g.cyl(a,-.88,z,.462,.137,STEEL,12)
    if hero:
        # Split the main axis into two playable corridors around observation.
        for x,d in ((15,7),(26,10),(38,6)):
            if x!=26:
                bank(g,x,0,d,4.16,4.60,g.wall)
            else:
                # The scanning mechanism must remain visible through the
                # narrow observation windows when the camera drops to eye level.
                g.solid(x,0,2.30,d,4.16,4.60)
                g.box(x,0,.24,d,4.16,.48,IRON,.14)
                g.box(x,0,1.07,d-.11,4.05,1.22,g.wall,.144)
                g.box(x,0,1.72,d,4.16,.17,STEEL,.134)
                g.panel(x,0,1.81,d-.27,3.91,BLACK,.14)
                for t in SIDES:
                    g.box(x+t*4.86,0,2.35,.27,4.12,2.16,IRON,.049)
                    for q in SIDES:
                        g.box(x+t*4.71,q*1.67,2.61,.12,.19,1.83,0,light=2)
                    g.box(x,t*1.98,3.49,d,.27,.15,IRON,.056)
                    g.box(x,t*1.98,3.36,d-.48,.16,.091,0,light=2)
                    for n in (-3.29,-1.47,1.47,3.29):
                        g.box(x+n,t*1.99,2.52,.103,.154,1.83,NICKEL)
                with g.at(cut=1):
                    g.box(x,0,4.01,d,4.16,1.184,g.wall,.22)
                    g.box(x,0,3.52,d+.14,4.38,.22,IRON,.24)
            for s in SIDES:
                g.box(x,s*2.14,1.1,d-.67,.239,1.34,BLACK)
                for k in range(5):
                    a=x+(k-2)*(d-.85)/5
                    g.box(a,s*2.269,1.12,(d-.95)/5-.086,.058,1.17,GLASS if x==26 else STEEL)
                    g.box(a,s*2.306,1.54,.48,.035,.064,0,light=2 if x==26 else 3)
                for t in SIDES:
                    g.box(x+t*(d/2-.117),s*2.071,1.59,.181,.336,2.68,IRON)
                    g.box(x+t*(d/2-.117),s*2.263,1.59,.086,.057,1.46,0,light=6)
            if x==26:
                for q in range(8):
                    px=x+(q-3.5)*1.17
                    if abs(px-x)<1.17:
                        continue
                    for y in SIDES:
                        g.cyl(px,y*.99,1.968,.41,.321,TEAL)
                        g.cyl(px,y*.99,2.21,.48,.226,0x275941)
                        g.cyl(px,y*.99,2.37,.37,.11,0,10,2)
                        g.cyl(px,y*.99,2.46,.242,.085,NICKEL)
                        g.cyl(px,y*.99,1.83,.47,.074,IRON)
                        g.cyl(px,y*.99,2.036,.437,.069,STEEL)
                        g.cyl(px,y*.99,2.115,.468,.073,RUBBER)
                        g.cyl(px,y*.99,2.313,.494,.036,STEEL)
                        g.cyl(px,y*.99,2.51,.128,.045,BLACK,8)
                        g.cyl(px,y*.99,2.549,.076,.044,0,8,2)
                        for t in SIDES:
                            g.box(px+t*.29,y*.99,2.388,.136,.17,.208,IRON,.038)
                            g.box(px+t*.29,y*.99,2.5,.076,.111,.063,BRASS)
                g.arc(x,0,1.827,1.63,.19,TEAL,28)
                g.arc(x,0,1.832,1.52,.051,0,28,2)
                g.panel(x,0,1.838,.51,1.61,IVORY)
                g.panel(x,0,1.839,1.61,.51,IVORY)
            else:
                for q in range(15):
                    g.panel(x+(q-7)*.34,0,2.12,.21,3.48,STEEL)
        for s in SIDES:
            with g.at(14,s*4.86):
                striped(g,0,0,.021,2,.75,5,BRASS)



def capacitor(g):
    hero = g.i in HEROES
    if hero:
        # Concentric, fully walkable inlaid discharge pit. A sweeper animation
        # and branching arcs can pass just above the 82 mm centre lens.
        with g.at(26,0):
            for r,z,c in ((4.73,.027,RUBBER),(4.38,.037,STEEL),(3.8,.044,IRON),
                          (3.4,.052,NICKEL),(2.87,.059,GLASS),(1.83,.067,TEAL),
                          (1.43,.072,GLASS),(.55,.082,TEAL)):
                g.face([(r*x,r*y,z) for x,y in circle(48)[:-1]],c)
            for k,(r,w,c) in enumerate(((4.66,.08,BRASS),(4.34,.075,NICKEL),(4.18,.16,RUBBER),
                                         (3.83,.081,TEAL),(3.32,.19,IRON),(2.79,.084,STEEL),
                                         (2.43,.042,NICKEL),(2.22,.15,GLASS),(1.53,.174,IRON),
                                         (1.15,.049,TEAL),(.61,.091,IRON))):
                g.arc(0,0,.088,r,w,c,48,3 if k in (3,5,8,10) else 0)
            for i in range(24):
                with g.at(yaw=i*15):
                    g.panel(3.977,0,.092,.29,.69,IRON,.047)
                    g.panel(4.024,-.256,.098,.094,.069,NICKEL)
                    g.panel(3.976,.105,.097,.171,.29,0,light=3 if i%3==0 else 6)
                    g.panel(3.013,0,.094,.124,.69,BRASS,.041)
                    g.panel(2.04,0,.092,.231,.074,TEAL)
                    if i%2==0:
                        g.arc(0,0,.103,2.64,.134,3,4,3,start=1,sweep=22)
                        g.panel(1.82,0,.098,.23,.124,IVORY)
            g.cyl(0,0,.094,.38,.034,0,20,6)
            # Four radial collector raceways and skewed brass induction wedges.
            for f in SIDES:
                for s in SIDES:
                    ax, ay = f*5.8,s*7.5
                    theta = degrees(atan2(ay,ax))
                    with g.at(yaw=theta):
                        for dy in (-.401,.401):
                            g.panel(6.34,dy,.033,3.54,.31,BLACK)
                            g.panel(6.34,dy,.037,3.50,.176,STEEL)
                            g.panel(6.34,dy,.043,3.40,.061,0,light=3)
                        for q in range(4):
                            g.panel(4.83+q*.844,0,.047,.107,1.33,RUBBER)
                            g.panel(4.83+q*.844,0,.053,.063,1.20,BRASS)
                    with g.at(ax,ay,yaw=theta):
                        g.solid(0,0,1.854,2.39,2.25,3.708)
                        g.box(0,0,.28,2.57,2.34,.55,IRON,.34)
                        g.box(0,0,.67,2.27,2.12,.28,NICKEL,.31)
                        g.box(0,0,1.16,2.03,1.88,.69,g.accent,.24)
                        # Chamfered trapezoid, hand-built sloping pole pieces.
                        lo=[(-.97,-.89,1.5),(.97,-.89,1.5),(.97,.89,1.5),(-.97,.89,1.5)]
                        hi=[(-.16,-.19,3.47),(.92,-.34,3.23),(.92,.34,3.23),(-.16,.19,3.47)]
                        for j in range(4):
                            g.face((lo[j-1],lo[j],hi[j],hi[j-1]),g.accent if j%2 else NICKEL)
                        g.face(hi,STEEL)
                        g.box(0,0,3.48,.61,.58,.177,NICKEL,.084)
                        g.cyl(0,0,3.63,.19,.19,0,12,3)
                        for t in SIDES:
                            g.pipe((0,t*.84,.65),(0,t*.84,2),.23,IRON)
                            g.pipe((0,t*.84,1.27),(0,t*.84,1.48),.243,0,10,3)
                        g.box(-1.043,0,1.22,.091,1.27,.18,RUBBER)
                        g.box(-1.101,0,1.22,.041,1.06,.049,0,light=6)
                        for t in SIDES:
                            g.pipe((-.832,t*.701,1.49),(-.114,t*.168,3.41),.083,IRON,8)
                            g.pipe((.93,t*.881,1.51),(.91,t*.329,3.24),.108,STEEL,8)
                            g.box(.156,t*.921,1.11,1.52,.118,.398,IRON,.04)
                            for j in range(5):
                                g.box(-.25+j*.207,t*.99,1.11,.071,.036,.204,STEEL)
                            g.cyl(.879,t*.901,.649,.127,.27,RUBBER,8)
                            g.cyl(.879,t*.901,.792,.094,.069,NICKEL,6)
                            g.wire([(1.02,t*.57,.687),(1.43,t*.57,1.3),
                                    (1.21,t*.49,2.81),(.86,t*.28,3.18)],.066,RUBBER,7)
                        for j in range(6):
                            dz = 1.68 + j*.24
                            g.box(-.943+j*.105,0,dz,.104,1.09-.13*j,.094,IRON)
                            g.box(-.998+j*.105,0,dz,.033,.856-.13*j,.044,TEAL)
                        g.cyl(0,0,3.49,.44,.113,RUBBER)
                        for c,s in circle(8)[:-1]:
                            g.cyl(.328*c,.328*s,3.569,.044,.117,BRASS,6)
        # Curving wall with a 10 m service opening on each end.
        for s in SIDES:
            for j in range(9):
                angle=42+j*12
                x,y=26+14.71*cos(radians(angle)),s*14.71*sin(radians(angle))
                with g.at(x,y,yaw=s*angle-90):
                    bank(g,0,0,3.18,.62,6.52,g.wall)
                    g.box(0,-.353,1.25,2.83,.14,.837,tone(g.tile,.88))
                    g.box(0,-.44,1.43,2.51,.039,.041,0,light=6)
                    if j%2==1:
                        for z,c in ((.42,IRON),(2.4,g.accent),(3.6,IRON)):
                            g.cyl(0,-.49,z,.51,.44,c)
                        g.cyl(0,-.49,1.99,.36,3.33,STEEL)
                        g.cyl(0,-.49,3.44,.433,.15,0,light=3)
                        g.solid(0,-.42,1.88,.91,.92,3.76)
    else:
        for s in SIDES:
            if g.i in BRIDGES:
                pipe_run(g,11,37,s,.85)
            else:
                for x in range(6,g.span-3,12):
                    with g.at(x,12.7*s):
                        g.solid(0,0,2.27,4.07,4.07,4.54)
                        for z,r,h,c in ((.36,2.31,.72,IRON),(.81,2.14,.21,NICKEL),
                                        (2.26,1.88,2.74,RUBBER),(3.84,2.07,.42,STEEL),
                                        (4.34,1.64,.611,g.accent)):
                            g.cyl(0,0,z,r,h,c,18)
                        for j in range(9):
                            g.cyl(0,0,1.1+j*.29,2.025,.143,BRASS if j%4 else NICKEL,18)
                        for j in range(6):
                            with g.at(yaw=j*60):
                                g.box(2.012,0,2.32,.12,.26,2.77,g.wall)
                                g.box(2.081,0,2.26,.051,.081,2.28,0,light=3)
                        g.arc(0,0,4.659,1.31,.14,RUBBER,18)
                        g.cyl(0,0,4.682,.96,.175,IRON)
                        g.arc(0,0,4.779,.61,.051,0,18,3)
        if g.i==11:
            for i in range(18):
                with g.at(25,0,yaw=i*20):
                    g.arc(0,0,.036,7.88,.32,IRON,4,start=1,sweep=18)
                    g.arc(0,0,.04,7.78,.107,0,4,3,start=3,sweep=13)


def incubator(g, x, y, large=False, lamp=3):
    with g.at(x,y):
        r = 2 if large else 1.36
        height = 4.12 if large else 3.65
        g.solid(0,0,height*.5,1.94*r,1.88*r,height)
        for z,rad,h,c in ((.135,1.16,.27,BLACK),(.362,1.049,.2,STEEL),
                          (.625,1.072,.26,g.wall),(.858,.939,.215,NICKEL),
                          (height-.65,.951,.216,STEEL),(height-.39,1.047,.33,g.wall),
                          (height-.184,.889,.167,IRON)):
            g.cyl(0,0,z,rad*r,h,c,16)
        # The glowing cell remains open on four faces, with an inner live core.
        for z in (.97,height-.78):
            g.cyl(0,0,z,.80*r,.107,0,16,lamp)
        g.cyl(0,0,1.15,.63*r,.257,IRON)
        g.cyl(0,0,1.30,.51*r,.074,TEAL)
        g.arc(0,0,1.348,.48*r,.047,0,16,lamp)
        for angle in range(45,360,90):
            with g.at(yaw=angle):
                g.box(.814*r,0,height*.5,.34,.49,height-.266,IRON,.093)
                g.box(.953*r,0,height*.49,.183,.32,height*.69,STEEL,.048)
                g.box(1.022*r,0,height*.49,.083,.087,height*.54,0,light=lamp)
                for z in (.61,height-.39):
                    g.box(1.04*r,0,z,.29,.61,.38,NICKEL,.084)
                    g.box(1.2*r,0,z,.049,.35,.155,BLACK)
                for s in SIDES:
                    g.pipe((.851*r,s*.27,.908),(.851*r,s*.27,height-.726),.055,BRASS,8)
        g.cyl(0,0,height-.066,.696*r,.133,GLASS,16)
        g.arc(0,0,height+.008,.617*r,.116,0,16,lamp)
        for j in range(8):
            with g.at(yaw=j*45):
                g.panel(.743*r,0,height-.089,.21,.17,NICKEL,.042)
                g.panel(.927*r,0,.776,.143,.47,BRASS)
                # Washers, captive nuts and slotted outer ring latches.
                g.cyl(.803*r,.127,height-.073,.069,.069,RUBBER,8)
                g.cyl(.803*r,.127,height-.027,.043,.041,NICKEL,6)
                g.cyl(.803*r,-.127,height-.073,.069,.069,RUBBER,8)
                g.cyl(.803*r,-.127,height-.027,.043,.041,NICKEL,6)
                g.box(1.054*r,0,.601,.121,.386,.216,IRON,.035)
                g.box(1.097*r,0,.605,.057,.246,.116,BLACK)
                g.box(1.12*r,0,.605,.028,.157,.046,0,light=lamp)
                g.arc(0,0,height+.017,.539*r,.047,BRASS,3,start=1,sweep=37)
                if j%2==1:
                    g.box(.958*r,0,height-.327,.291,.646,.416,IRON,.061)
                    g.box(1.072*r,0,height-.334,.104,.482,.207,BLACK)
                    for q in range(3):
                        g.box(1.107*r,(q-1)*.119,height-.336,.049,.044,.146,NICKEL)
                    g.wire([(.708*r,.28,.92),(.697*r,.316,1.47),(.752*r,.345,height-1.42),
                            (.748*r,.346,height-1.09),(.628*r,.29,height-.661)],.041,TEAL,6)
                else:
                    # Strip ties connecting the inspection corners of each vat.
                    g.box(1.041*r,0,.239,.193,.589,.346,STEEL,.037)
                    g.box(1.099*r,0,.239,.101,.329,.218,RUBBER)
                    g.panel(.926*r,0,height-.19,.277,.243,BRASS,.033)
                    g.wire([(1.07*r,.224,.36),(1.2*r,.224,.261),
                            (1.32*r,.366,.138),(1.32*r,.557,.061)],.044,IRON,6)
        g.arc(0,0,height+.013,.329*r,.056,TEAL,24)
        g.cyl(0,0,height+.033,.213*r,.059,IRON,12)
        g.cyl(0,0,height+.077,.156*r,.036,GLASS,12)
        for i in range(12):
            with g.at(yaw=i*30):
                g.panel(.445*r,0,height+.026,.103,.057,NICKEL)
                g.panel(.38*r,0,height+.025,.053,.031,0,light=lamp)
        if large:
            g.arc(0,0,height+.011,.449*r,.104,0,16,6)
            g.panel(0,0,height+.015,.085,.863,TEAL)
            g.panel(0,0,height+.016,.863,.085,TEAL)
        if g.i in (6,9,11):
            for j in range(5):
                with g.at(yaw=72*j+g.i):
                    g.wire([(.61*r,.2,1.24),(.48*r,.14,1.49),(.51*r,-.09,2.05),
                            (.31*r,-.19,2.44),(.38*r,.19,height-.907)],.086,BLOOD)
                    g.cyl(.462*r,-.092,2.13,.14,.31,RUST,8,taper=.081)


def hive(g):
    hero = g.i in HEROES
    for s in SIDES:
        for x in range(7,g.span-5,13):
            with g.at(x,13.17*s,yaw=0 if s==1 else 180):
                cover_plate(g,0,0,8.06,5.17,0x927550)
                for q in SIDES:
                    for t in SIDES:
                        with g.at(q*3.48,t*1.95,yaw=-q*t*45):
                            g.box(0,0,.79,1.63,.33,1.58,g.wall,.096,kind='Fixed')
                            g.box(0,0,1.59,1.49,.22,.077,BRASS,.055)
                    g.box(q*4.05,0,1.27,.39,3.04,2.54,IRON,.076,kind='Fixed')
                    g.box(q*4.05,0,2.57,.29,2.86,.079,0,light=5)
                for q in range(5):
                    g.panel(-2.27+q*1.139,-.04,.031,.047,4.66,tone(BRASS,.73))
                if (g.i+x+s)%3==0:
                    workstation(g,True)
                else:
                    for q in (-2.36,0,2.36):
                        g.solid(q,.61,1.20,1.73,1.66,2.4)
                        g.cyl(q,.61,1.13,.881,2.26,g.wall)
                        g.cyl(q,.61,2.34,.763,.16,STEEL)
                        for z in (.63,1.99):
                            g.cyl(q,.61,z,.923,.11,BRASS)
                        g.arc(q,.61,2.432,.636,.053,0,14,5)
                        g.box(q,-.298,1.27,.59,.109,.41,IRON)
                        g.box(q,-.359,1.27,.43,.034,.08,0,light=3)
                        g.cyl(q,.61,2.431,.501,.043,IRON)
                        g.arc(q,.61,2.471,.316,.044,BRASS,12)
                        g.panel(q,.61,2.479,.34,.097,NICKEL)
                        for k in (-1,1):
                            g.box(q+.719*k,.051,1.16,.116,.107,1.42,STEEL)
                            g.box(q+.719*k,.028,1.76,.161,.151,.117,RUBBER)
                            g.panel(q+k*.412,.61,2.466,.094,.084,STEEL)
                        for j in range(4):
                            g.box(q,-.319,.793+.094*j,.444,.087,.036,STEEL)
    if hero:
        for x in (20,32):
            for s in SIDES:
                cover_plate(g,x,7*s,4.73,4.69,IRON)
                incubator(g,x,7*s)
                g.arc(x,7*s,.047,2.26,.116,STEEL,24)
                for q in SIDES:
                    g.wire([(x+.47*q,7*s,.044),(x+.47*q,4.3*s,.044),
                            (x+1.79*q,3*s,.044),(x+3.03*q,3*s,.044)],.049,BLACK)
                    g.panel(x+.52*q,4.29*s,.078,.099,.321,BRASS)
                    g.panel(x+3.03*q,3*s,.074,.561,.465,IRON,.102)
                    g.panel(x+3.03*q,3*s,.081,.471,.268,NICKEL,.042)
                    g.panel(x+3.03*q,3*s,.087,.317,.147,RUBBER,.036)
                    for dy in (-.11,.11):
                        g.panel(x+3.03*q+dy,3*s,.093,.041,.087,TEAL)
        cover_plate(g,42,0,6.42,8.17,RUBBER)
        incubator(g,42,0,True)
        g.arc(42,0,.048,3.03,.168,BRASS,24)
        for s in SIDES:
            for j in range(4):
                g.panel(25.24+j*.491,2.57*s,.028,.172,.51,TEAL)
        for i in range(2):
            cover_plate(g,11.21+i*3,0,2.74,2.29,IRON)
            g.panel(11.21+i*3,0,.036,1.8,1.91,TEAL,.25)
            for q in range(4):
                g.panel(10.49+i*3+.467*q,0,.044,.096,1.62,0,light=3)
        if g.i!=0:
            with g.at(36,-10.07,yaw=38):
                g.wire([(0,2,.07),(.5,1,.08),(.1,.036,.076),(1.34,-.99,.057)],.094,BLOOD)
    elif g.i in BRIDGES:
        for s in SIDES:
            for x in (15,32):
                cover_plate(g,x,8.41*s,2.01,2.16,STEEL)
                for k in range(6):
                    g.panel(x+(k-2.5)*.24,8.41*s,.03,.127,1.38,IRON)
    elif g.i==11:
        for s in SIDES:
            for x in (14,28,42):
                incubator(g,x,8.18*s,False,4 if x==28 else 3)
                for q in range(3):
                    g.wire([(x,8*s,.051),(x+q,6*s,.064),(x-1.42+q,4.22*s,.055),
                            (x+2.03,1.73*s,.048)],.051,BLOOD)
    else:
        for s in SIDES:
            incubator(g,20,7.67*s)
            incubator(g,38,7.82*s)


DETAIL = {17:dock, 18:quarters, 19:capacitor, 20:ward, 21:hive}
