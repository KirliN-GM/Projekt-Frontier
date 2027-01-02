// Member functions of FrontierHabitat::Studio. All dimensions in metres.
// The anchors are the existing deck, upright and cap, never a camera or a
// random point on the navigation path. Rebuilding one sector in isolation
// must give the same branches, erosion and bolt orientations.
struct Scatter
{
    unsigned state;
    double Next()
    {
        state=state*1664525u+1013904223u;
        return double(state>>8)*(1./16777216.);
    }
};

// A directional shard with two mismatched rings. Asymmetric shoulders
// break the silhouette even under the steep overhead camera.
void Shard(Point base,Point u,Point v,Point tip,double width,double aspect,Tone colour,Scatter& random)
{
    const double phase=random.Next()*Tau;
    const Point crest=base+(tip-base)*(.44+.26*random.Next());
    Point root[6],edge[6];
    for(int i=0;i<6;++i)
    {
        const Point dir=Polar(u,v*aspect,phase+Tau*(i+.22*random.Next())/6.);
        root[i]=base+dir*(width*(.81+.16*random.Next()));
        edge[i]=crest+dir*(width*(.53+.29*random.Next()));
    }
    for(int i=0;i<6;++i)
    {
        const int j=(i+1)%6;
        emit.tri(root[i],root[j],edge[j],Shade(colour,153+unsigned(random.Next()*40.)));
        emit.tri(root[i],edge[j],edge[i],Shade(colour,203));
        emit.tri(edge[i],edge[j],tip,Shade(colour,215+unsigned(random.Next()*41.)));
    }
}

// Midrib with a folded blade on each side. Both faces are modelled since
// the colony material is single-sided. The base penetrates the substrate.
void Rosette(Point anchor,Point u,Point v,Point normal,double size,int blades,Scatter& random)
{
    for(int i=0;i<blades;++i)
    {
        const Point axis=Polar(u,v,i*2.39996+.43*random.Next());
        const double reach=size*(.58+.42*random.Next());
        const Point across=Cross(normal,axis)*(reach*(.104+.082*random.Next()));
        const bool shrub=normal.z>.9;
        const double bend=shrub?.36:.15;
        const Point knee=anchor+axis*(reach*.38)+normal*(bend*size+.024);
        const Point tip=anchor+axis*reach+normal*(.016+((shrub?.22:.02)+.14*random.Next())*size);
        const Tone leaf=map==21?(i%2?0x399886:0x73BBA0):(i%3?0x71903C:0xA8BE5C);
        for(double side:{-1.,1.})
        {
            const Point edge=knee+across*side-normal*(size*.073);
            const Point a=side>0?anchor:tip,b=side>0?tip:anchor;
            const Tone paint=side>0?leaf:Shade(leaf,187);
            emit.tri(a,knee,edge,Shade(paint,185));
            emit.tri(knee,b,edge,paint);
            emit.tri(a,edge,knee,Shade(paint,114));
            emit.tri(knee,edge,b,Shade(paint,153));
        }
    }
}

// End fittings and a pair of fluted service lines anchored between the
// existing cargo-bay stanchion and its protective chassis.
void ServiceRiser(Point foot,Point n,Point u,int sector)
{
    const Point root=foot+n*.293+Z*1.14;
    for(double side:{-1.,1.})
    {
        const Point p=root+u*(side*.157);
        const Point elbow=p+Z*(1.46+.085*((sector+1)%3));
        Pipe(p,elbow,.048,.048,side<0?c.mark:c.coat,10,false);
        Pipe(elbow+n*.043,elbow-n*.143,.055,.055,c.rim,10);
        for(double dist:{.075,.18,1.31})
        {
            const Point joint=p+Z*dist;
            Pipe(joint-Z*.032,joint+Z*.032,.064,.064,dist<.1?c.dark:c.rim,10);
        }
        for(int j=0;j<4;++j)
        {
            const Point clip=p+Z*(.37+j*.214);
            Beam(clip-n*.165,clip+n*.008,.061,c.dark);
            Pipe(clip-Z*.033,clip+Z*.033,.077,.077,c.rim,8,false);
        }
    }
    HeatSink(foot+n*.309+Z*.641,u,n,sector);
}

// Keep the original survey markings visible either side of the insert.
// Control points all fall within the checked 3 m level route sample.
void DeckInsert(Point at,int key)
{
    const Point base=at-Z*.076;
    const Tone steel=Shade(c.rim,201);
    if(map==3 || map==8 || map==12 || map==10)
    {
        // Raised lip with six drainage slots, or a faceted pulse conduit.
        const int count=map==10?4:12;
        Pipe(base,at+Z*.013,.445,.40,c.dark,count);
        const Point top=at+Z*.017;
        Rim(top,X,Y,.395,.049,steel,count);
        if(map==10)
        {
            Rim(top+Z*.002,X,Y,.266,.032,c.rim,4);
            Rim(top+Z*.004,X,Y,.175,.064,Bulb,4);
            return;
        }
        for(int j=-3;j<=3;++j)
        {
            const Point p=top+X*(.093*j);
            const Point cross=Y*(.318-.015*j*j);
            Panel(p,X*.029,cross,j==0?c.mark:c.coat);
            Panel(p+Z*.002+X*.023,X*.005,cross,steel);
        }
        return;
    }
    // Vary the offset on the runway so access covers do not form another
    // uninterrupted guideline. Do not mask the painted arrow or hazard band.
    const double sign=key%2?1.:-1.;
    const Point p=at+X*(map==4?-1.03:1.04)+Y*(sign*.18);
    const bool lit=map==4 || map==14;
    Box(p-Z*.028,{.41,.63,.084},c.dark);
    const Point top=p+Z*.017;
    Panel(top,X*.171,Y*.286,steel);
    Panel(top+Z*.002,X*.152,Y*.238,Shade(c.coat,161));
    for(int j=-2;j<=2;++j)
    {
        const Point bar=top+Y*(.087*j)+Z*.005;
        Panel(bar,X*.136,Y*.027,lit && (j+key)%3?Bulb:c.coat);
        Panel(bar-Y*.023+Z*.002,X*.133,Y*.004,c.rim);
    }
    for(double s:{-1.,1.})for(double t:{-1.,1.})
        Rim(top+X*(s*.146)+Y*(t*.257)+Z*.002,X,Y,.019,.014,c.dark,6);
}

void GroundFringe(Point at,int key)
{
    // Match the route sample used for Motif. Never scatter on a ramp,
    // a central sightline or the Khepri escort's 65.9 m moving track.
    if(map==2 && at.x>=42. && at.x<112.)return;
    if(map!=2 && map!=5 && map!=6 && map!=7 && map!=9 && map!=15)
    {
        DeckInsert(at,key);
        return;
    }
    Scatter random{unsigned(map*71819+key*6101)};
    const bool crystal=map==6||map==9||map==15;
    const Tone tone=map==7?0x5E4140:map==2?0xC48A56:map==9?0x8AC6E9:0xC1E2ED;
    const Point origin=at-Z*.069;
    const double shift=(random.Next()-.5)*1.44;
    for(int i=0;i<4;++i)
    {
        const double spread=(random.Next()-.5)*.57;
        const Point p=origin+X*(shift+spread)+Y*(.12*std::sin(i*2.23+key));
        if(map==5)
        {
            if(i%2==0) Rosette(p,X,Y,Z,.23+.15*random.Next(),9,random);
            continue;
        }
        const double radius=.066+.103*random.Next();
        const double h=crystal?.156+.135*random.Next():.105+.071*random.Next();
        const Point tip=p+Z*h+X*(spread*.21);
        Shard(p,X,Y,tip,radius,crystal?.61:.795,tone,random);
        if(map==7 || map==9)
            Shard(p+Y*.05,X,Y,p+Y*.115+Z*(h*.87),.037,.56,i==0?Bulb:c.mark,random);
    }
}

// Each fastener has a captive hex, a dark socket and a brushed locating
// ring. The top of the highest bolt sits below the handle of the case.
void CapScrew(Point p,Point u,Point v,double phase)
{
    const Point axis=Cross(u,v);
    Rim(p+axis*.003,u,v,.052,.025,0x151A21,10);
    Pipe(p-axis*.003,p+axis*.013,.034,.029,c.rim,6,false);
    const Point top=p+axis*.013;
    Rim(top,u,v,.029,.015,c.rim,6);
    Rim(top-axis*.002,Polar(u,v,phase),Polar(v,u*(-1.),phase),.018,.017,c.dark,6);
}

void FlowMeter(Point p,Point u,Point n,int key,Scatter& random)
{
    Pipe(p-n*.006,p+n*.031,.172,.158,c.dark,16);
    const Point rim=p+n*.034;
    Rim(rim,u,Z,.163,.023,c.rim,20);
    const double start=Tau*.68;
    Rim(rim+n*.002,u,Z,.127,.013,c.mark,10,start,start+Tau*.26);
    Rim(rim+n*.002,u,Z,.127,.013,0x9CC8C9,18,start+Tau*.28,start+Tau*.64);
    for(int i=0;i<11;++i)
    {
        const Point dir=Polar(u,Z,start+Tau*.064*i);
        const Point side=Cross(n,dir);
        Panel(rim+dir*.102+n*.004,dir*(i%2?.008:.015),side*.004,i%5?c.rim:Bulb);
    }
    const Point pos=rim+n*.008;
    const Point axis=Polar(u,Z,start+Tau*(.16+.37*random.Next()));
    const Point edge=Cross(n,axis)*.009;
    emit.tri(pos-axis*.023-edge,pos+axis*.10,pos-axis*.023+edge,0xFFCE63);
    Pipe(pos-n*.012,pos+n*.006,.019,.016,0x778588,6);
    for(int i=0;i<4;++i)
        Panel(p-Z*.215+u*((i-1.5)*.068)+n*.003,u*.027,Z*.018,i<=key%4?Bulb:c.rim);
}

void HeatSink(Point p,Point u,Point n,int key)
{
    Panel(p+n*.005,u*.193,Z*.288,0x0C161D);
    for(int i=-4;i<=4;++i)
    {
        const Point inner=p+Z*(.058*i+.012)+n*.006;
        const Point outer=inner-Z*.027+n*.038;
        const Point tangent=u*.176;
        emit.quad(outer-tangent,outer+tangent,inner+tangent,inner-tangent,
                  i==key%9-4?c.mark:c.coat);
        Panel(outer,tangent,Z*.005,c.rim);
        Panel(inner-Z*.012,tangent,Z*.006,(map==7||map==13)?Bulb:0x334355);
    }
    for(double side:{-1.,1.})
    {
        const Point post=p+u*(side*.19)+n*.018;
        Beam(post-Z*.29,post+Z*.29,.024,c.coat);
    }
}

void Capacitor(Point p,Point u,Point n,int key)
{
    const int count=map==19?3:2;
    for(int i=0;i<count;++i)
    {
        const Point axis=p+u*((i-(count-1)*.5)*.145)+n*.002;
        const Tone paint=(map==20?0xAACFC6:map==18?0x4F918F:0xAF704A);
        Pipe(axis-Z*.244,axis+Z*.244,.052,.052,paint,10);
        for(double side:{-1.,1.})
        {
            const Point collar=axis+Z*(side*.23);
            Pipe(collar-Z*.029,collar+Z*.029,.056,.056,c.rim,10);
        }
        if(map==19)
        {
            for(int j=0;j<7;++j)
            {
                const Point coil=axis+Z*((j-3)*.052);
                Pipe(coil-Z*.014,coil+Z*.014,.058,.058,j==key%7?Bulb:0xDC955B,10,false);
            }
        }
        else
        {
            for(int j=0;j<7;++j)
                Panel(axis+n*.053+Z*((j-3)*.05),u*.018,Z*.016,j<(key+i*2)%6?Bulb:c.dark);
        }
    }
}

// HabitatLayout checked the dimensions of each tactical case, floor
// contact and side exits. No extra colliders or navigation modifiers.
void CaseDetail(const ShieldSite& site,Point f,Point r,double d,double w,double h)
{
    const Point floor=site.Feet();
    Scatter random{unsigned(site.level*73039+site.district*11969+site.x)};
    for(double sign:{-1.,1.})
    {
        const Point n=r*sign,u=f*(-sign);
        const Point end=floor+n*w+Z*(h*.5);
        const int key=site.district+(sign>0?2:0);
        const Point plate=end+n*.007;
        Panel(plate,u*(d-.046),Z*.401,c.coat);
        Panel(plate+n*.002,u*(d-.07),Z*.368,Shade(c.dark,180));
        for(double s:{-1.,1.})
        {
            CapScrew(floor+Z*h+f*(s*(d-.066))+n*(w-.094),f,r,random.Next()*Tau);
            const Point rail=plate+u*(s*(d-.06));
            Beam(rail-Z*.4,rail+Z*.4,.014,c.rim);
            Panel(rail+n*.015+Z*.22,u*.013,Z*.081,c.mark);
            const Point lock=floor+f*(s*d)+n*(w-.094)+Z*(h*.49);
            const Point side=r*s;
            Beam(lock-Z*.22,lock+Z*.22,.043,c.coat);
            Panel(lock+f*(s*.044),side*.036,Z*.14,c.dark);
            Panel(lock+f*(s*.047),side*.021,Z*.061,c.mark);
            for(double offset:{-.177,.177})
                Panel(lock+f*(s*.045)+Z*offset,side*.018,Z*.014,c.rim);
        }
        const Point face=plate+n*.004;
        if(map==2||map==3||map==11||map==17) FlowMeter(face,u,n,key,random);
        else if(map==12||map==18||map==19||map==20) Capacitor(end,u,n,key);
        else if(map==5||map==21)
        {
            for(int i=-1;i<=1;++i)
            {
                const Point root=plate+Z*(i*.22)+u*(.068*std::sin(double(i+key)));
                Rosette(root,u,Z,n,.145,10,random);
                Pipe(root+n*.001,root+n*.04,.042,.024,map==21?Bulb:c.mark,7);
            }
        }
        else if(map==9||map==10)
        {
            for(int j=0;j<9;++j)
            {
                const Point base=plate+Z*((j/3-1)*.207)+u*((j%3-1)*.148);
                Shard(base,u,Z,base+n*(.037+.021*random.Next())+Z*.026,.083,1.19,
                      j==4?Bulb:j%2?c.mark:c.rim,random);
            }
        }
        else HeatSink(face,u,n,key);
        if(map>=17)
        {
            // Service cassettes on the deck-side rails. The profile remains
            // below the existing handle and within the door's lateral span.
            const Point cassette=floor+Z*(h+.006)+n*(w-.342);
            Box(cassette,{.36,.174,.017},Shade(c.coat,155),0.);
            const Point panel=cassette+Z*.011;
            Panel(panel,f*.166,r*.075,c.rim);
            Panel(panel+Z*.002,f*.153,r*.062,c.dark);
            for(int j=-2;j<=2;++j)
                Panel(panel+Z*.004+f*(.055*j),f*.018,r*.05,
                      j+2==key%5?Bulb:(map==20?0xA9E3D8:c.mark));
            if(map==21)
            {
                const Point joint=face+Z*.289;
                for(int j=-4;j<=4;++j)
                {
                    const Point p=joint+u*(j*.041)-Z*(.024*std::cos(j*1.45));
                    Shard(p-n*.004,u,Z,p+n*.045,.024,.9,j%2?c.rim:Bulb,random);
                }
            }
        }
        if(map==6||map==15)
        {
            for(int i=-2;i<=2;++i)
            {
                const Point head=end+Z*(h*.5-.088)+u*(i*.097)+n*.025;
                const double length=.092+.192*random.Next();
                Shard(head,u,n,head-Z*length+n*.015,.039,.93,0xC6EAF2,random);
            }
        }
        if(map==2||map==11||map==13)
        {
            // The inspected flat apron extends a metre around the case.
            for(int j=0;j<7;++j)
            {
                const double outward=.07+.28*random.Next();
                const Point foot=floor+n*(w+outward)+u*((random.Next()-.5)*d*2.)-Z*.021;
                const double radius=.054+.072*random.Next();
                Shard(foot,X,Y,foot+Z*.079,radius,.738,map==2?0xCB9C63:0x865B47,random);
            }
        }
    }
}
