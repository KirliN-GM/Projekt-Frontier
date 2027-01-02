// Included in FrontierArms::Sculpt. Every ornament is authored in the existing
// joint's local frame. Both detail levels have the same silhouette and markings.
    static constexpr Color Porcelain=0xE2E5D9, Titanium=0x82929B, Champagne=0xC59869;
    static constexpr Color Smoke=0x1C2731, Glass=0x103246;

    // A continuous overmoulded cable. The X coordinate is strictly increasing so
    // a Y reference vector stays transverse, even at the tightest bend.
    void loom(Point a,Point b,Point c,Point d,double radius,Color jacket)
    {
        const int steps=high?26:14, sides=high?12:8;
        unsigned prev=0;
        for(int i=0;i<=steps;++i)
        {
            const double t=double(i)/steps,u=1.-t;
            const Point center=a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+d*(t*t*t);
            const Point tangent=((b-a)*(u*u)+(c-b)*(2.*u*t)+(d-c)*(t*t)).unit();
            const Point right=tangent.cross({0,1,0}).unit(), up=tangent.cross(right);
            const unsigned cur=unsigned(out.vertices.size());
            for(int j=0;j<sides;++j)
            {
                const double angle=Circle*j/sides;
                const Point norm=right*std::cos(angle)+up*std::sin(angle);
                vertex(center+norm*radius,norm,j==0?brushed(jacket,65):jacket);
            }
            if(i>0)for(int j=0;j<sides;++j)
            {
                const unsigned k=(j+1)%sides;
                tri(prev+j,prev+k,cur+k);
                tri(prev+j,cur+k,cur+j);
            }
            prev=cur;
        }
    }

    // Ceramic serial plate, a one-based family and a stable two-digit catalogue
    // number. Readable from either side. No dependency on fonts, UVs or decals.
    void stencil(double x,double y,double z,double scale)
    {
        static constexpr unsigned digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        static constexpr double seg[][4]={{-.27,.65,.27,.65},{.32,.56,.32,.11},
            {.32,-.11,.32,-.56},{-.27,-.65,.27,-.65},{-.32,-.11,-.32,-.56},
            {-.32,.11,-.32,.56},{-.27,0,.27,0}};
        const int code[]={kind+1,(style+1)/10,(style+1)%10};
        const double s=y<0?1.:-1.;
        slab(x-2.27*scale,x+2.27*scale,z-1.09*scale,z+1.09*scale,.13,Smoke,.28*scale,y);
        for(int j=0;j<3;++j)for(int k=0;k<7;++k)
        {
            if(!(digits[code[j]]&(1u<<k))) continue;
            const auto& bar=seg[k];
            const double center=x+s*scale*(j*1.17-1.05+(j==0?-.29:0.));
            const double face=y-s*.156;
            // Flat silk-screen ink. Deliberately offset the vertical strokes
            // from horizontal ones to avoid intersecting faces on narrow IDs.
            const double sx=bar[0]==bar[2]?.079:.0,sz=sx==0?.079:0.;
            const double l=center+s*scale*(bar[0]-sx),r=center+s*scale*(bar[2]+sx);
            const double hi=z+scale*(std::max(bar[1],bar[3])+sz);
            const double lo=z+scale*(std::min(bar[1],bar[3])-sz);
            plate({{l,lo},{r,lo},{r,hi},{l,hi}},.037,j==0?trim:Porcelain,0.,face);
        }
        brace(x-s*.608*scale,z-.75*scale,x-s*.608*scale,z+.75*scale,.045*scale,.042,f.mark,y-s*.159);
    }

    // Recessed wheel with etched white index, twin graduated rings, and one
    // luminous register. Used on the scope, side meter and plasma resonator.
    void dial(double x,double side,double z,double r)
    {
        const double s=side<0?-1.:1.;
        auto layer=[&](double lo,double hi,double a,double b,Color paint,int count)
        {
            tube({x,side+lo*s*r,z},{x,side+hi*s*r,z},r*a,r*b,paint,count);
        };
        layer(-.3,.09,1.08,1.06,Black,24);
        layer(.07,.22,1.03,.96,Titanium,24);
        layer(.19,.28,.91,.88,Smoke,24);
        layer(.26,.32,.68,.67,Glass,24);
        const int n=high?20:10;
        for(int i=0;i<n;++i)
        {
            const double a=Circle*i/n,dx=r*std::sin(a),dz=r*std::cos(a);
            const double h=side+s*.295*r;
            brace(x+.708*dx,z+.708*dz,x+.852*dx,z+.852*dz,
                r*.038,r*.041,i==0?f.mark:i%(n/5)?Titanium:Porcelain,h);
        }
        const double angle=Circle*(style+1)/17.;
        brace(x,z,x+.62*r*std::sin(angle),z+.62*r*std::cos(angle),
            .055*r,.049*r,f.glow,side+s*.35*r);
        layer(.29,.437,.24,.167,Champagne,8);
    }

    // Layered shields over the exposed fore-end. Long and compact families
    // share the shoulder, but not the number or pitch of the individual scales.
    void mantle(double end)
    {
        const double rear=13.4, width=shortArm?3.62:energy?4.7:4.;
        const double back=rear+.45, front=end-1.2;
        const double span=front-back;
        const int n=std::max(2,int(span/(kind==2?7.3:5.35)));
        const double pitch=span/n;
        const double height=kind==8?16.1:kind==3?15.35:14.94;
        for(int side:{-1,1})
        {
            const double y=side*(width-.66);
            const double ridge=y+side*1.01;
            slab(rear,end-.62,12.57,height-.37,1.11,Smoke,.45,y);
            for(int i=0;i<n;++i)
            {
                const double a=back+pitch*i,b=a+pitch-.195;
                const double top=height+(i==n-1?.46:0.)+(kind==2?.35:0.);
                const double fall=i==0?.56:.91;
                const auto coat=i==n-1?f.rail:(i==0&&kind==7?f.mark:f.shell);
                plate({{a,top-.69},{a+.34,12.81},{b-.82,12.36},{b,top-fall},{b-.62,top+.13},
                    {a+.58,top+.13}},1.26,coat,.19,y);
                // Strata with a sloping leading edge and one narrow accent.
                const auto bead=i==n-1?trim:i==0?f.mark:Smoke;
                brace(a+.36,top-.74,b-.58,top-.74,.172,.12,bead,ridge+side*.26);
                if(high)
                {
                    for(int j=0;j<2;++j)
                    {
                        const double h=a+.4+(b-a-1.38)*(.38+j*.37);
                        slab(h,h+.34,top+.026,top+.18,.78,Smoke,.062,y);
                    }
                }
            }
            const double a=back+.28,b=front-.15;
            const double outer=side*(width+.21);
            const double cableY=outer+side*(energy?1.93:1.04);
            const double curve=std::min(span*.25,2.4);
            // Split conduit tucked beneath the shield lip. Respect reload,
            // support hand and magazine clearance underneath the chassis.
            for(int cable=0;cable<2;++cable)
            {
                const double z=11.4+cable*.61;
                const double lift=cable==0?-.77:-.54;
                loom({a,outer,z},{a+curve,cableY,z+lift},
                    {b-curve,cableY,z+lift},{b,outer,z},.215,
                    cable==0?Smoke:energy?f.glow:Champagne);
            }
            for(double x:{a,b})
            {
                slab(x-.68,x+.68,10.48,13.55,.61,Iron,.33,outer);
                slab(x-.51,x+.51,11.02,12.49,.18,Seal,.25,outer+side*.64);
                brace(x,11.21,x,12.32,.165,.086,f.mark,outer+side*.833);
            }
        }
        // Do not conceal class colour tabs below the assembly.
        if(!shortArm)
        {
            bolt(back+.28,12.93,width+.84,.276);
            bolt(front-.15,12.93,width+.84,.276);
        }
    }

    void regularFinish()
    {
        const double shoulder=shortArm?-12.5:-19.1;
        const double end=foreEnd();
        mantle(end);
        for(int s:{-1,1})
        {
            const double heel=shoulder+4.31;
            // A soft cheek pad on a darker seam. Labels sit forward of the
            // original butt stripe and away from the upgrade pips.
            slab(shoulder+1.61,shoulder+7.61,11.1,13.33,.321,Seal,.55,s*3.07);
            stencil(heel+.29,s*3.46,12.17,.927);
            dial(.94,s*4.44,10.29,1.53);
            if(p.sight==2)dial(4.63,s*2.66,18.92,1.23);
            if(kind==8)dial(end-8,s*7.68,10.69,1.85);
            const double a=shoulder+1.89,b=shortArm?-3.31:-5.5;
            // True open loop above the rear bracket, with knurled ferrules.
            loom({a,1.93*s,11.4},{a+.25,2.56*s,18.5},
                {b-1.54,2.27*s,15.46},{b,1.92*s,10.34},.384,Iron);
            for(double x:{a,b})
            {
                slab(x-.71,x+.71,9.23,13.54,.8,Gunmetal,.29,s*1.98);
                tube({x,1.98*s,13.2},{x,1.98*s,13.91},.762,.79,Champagne,12);
            }
        }
        if(p.sight==2)
        {
            // Shallow anti-reflection lens and thin internal retaining rim.
            // Neither extension changes the optical centre or outlet socket.
            tube({17.72,0,18.92},{18.03,0,18.92},2.91,2.65,Glass,28);
            tube({18.,0,18.92},{18.15,0,18.92},2.56,2.22,0x235C72,28);
            ring(18.08,18.19,18.92,2.32,Titanium,2.205,0,28);
            ring(-7.18,-6.76,18.92,2.16,Glass,0,0,24);
            for(int j=0;j<18;++j)
            {
                const double angle=Circle*j/18;
                const double y=1.6*std::sin(angle),x=4.63+1.6*std::cos(angle);
                tube({x,y,21.03},{x,y,22.26},.133,.118,j%3?Smoke:Titanium,8);
            }
        }
        if(kind==3)
        {
            for(int i=0;i<5;++i)
                ring(tip-7.5+i*.61,tip-7.12+i*.61,5.96,1.92,
                    i==4?Champagne:Seal,1.52,0,20);
        }
    }

    void housingFinish()
    {
        switch(kind)
        {
        case 4:
            for(int s:{-1,1})
            {
                stencil(-1.59,2.89*s,11.57,.82);
                dial(-1.72,2.51*s,7.82,.81);
                const double end=tip-5.3;
                slab(end-2.25,end-.36,9.96,12.81,.26,Gunmetal,.27,2.8*s);
                for(int i=0;i<3;++i)
                    brace(end-1.85,10.42+i*.82,end-.84,10.42+i*.82,
                        .136,.082,i==0?f.mark:Titanium,3.08*s);
            }
            bolt(1.11,9.68,2.705,.308);
            break;
        case 5:
            for(int s:{-1,1})
            {
                const double y=12.52*s;
                for(int i=0;i<4;++i)
                {
                    const double a=-8.28+6.6*i;
                    plate({{a,-11.98},{a+5.53,-11.98},{a+6.21,-8.25},
                        {a+4.2,-6.64},{a+1.07,-6.64},{a,-7.76}},3.42,
                        i==0?f.mark:f.shell,.46,y);
                    for(int j=0;j<3;++j)
                        brace(a+1.1+j*1.25,-11.17,a+2.09+j*1.25,-8.05,
                            .293,.19,Smoke,s*15.98);
                }
                stencil(8.67,s*16.23,-9.41,1.48);
                dial(16.09,s*15.94,-9.35,1.89);
                loom({-6.61,y,-9.1},{-5.8,s*15.68,-2.81},
                    {15.25,s*14.64,-3.22},{17.1,y,-9.63},.56,Champagne);
                for(double x:{-6.26,16.58})
                {
                    tube({x,y,-8.32},{x,y,-6.12},1.26,.98,Smoke,12);
                    tube({x,y,-6.36},{x,y,-5.95},.99,1.01,Titanium,12);
                }
            }
            for(int i=0;i<18;++i)
            {
                const double a=i*Circle/18;
                const double y=15.74*std::sin(a),z=-18.+15.74*std::cos(a);
                ring(22.8,27.32,z,.817,i%3?Smoke:Titanium,0,y,10);
                ring(24.07,24.83,z,.943,i%3?Alloy:trim,0,y,10);
            }
            break;
        case 6:
            for(int s:{-1,1})
            {
                slab(-4,15,14.4,18.35,2.4,Iron,.74,s*7.3);
                stencil(5.2,s*9.79,16.53,1.49);
                dial(-1.62,s*9.76,16.34,1.64);
                for(int i=0;i<4;++i)
                    brace(9.43+i*1.29,15.26,9.85+i*1.29,17.4,.285,.23,Smoke,s*9.73);
                loom({12.,s*7.5,16.21},{17.,s*9.6,23.04},
                    {tip-16.35,s*6.28,21.13},{tip-12.,s*6.3,15.02},.52,f.mark);
                for(int i=0;i<5;++i)
                    brace(-15.9+i*1.78,8.35,-14.87+i*1.78,14.67,.43,.48,
                        i==0?Champagne:Smoke,8.86*s);
                slab(tip-13.32,tip-10.87,14.33,17.92,1.32,Iron,.55,s*6.32);
                slab(tip-12.86,tip-11.45,17.63,18.22,.96,Titanium,.23,s*6.32);
            }
            break;
        default:regularFinish();break;
        }
    }

    void rotorFinish()
    {
        // All radial decoration belongs to the rotating index range. Thread
        // the coloured end stops round the hub, clear of the individual ports.
        for(int i=0;i<2*p.front;++i)
        {
            const double a=i*Circle/(2*p.front);
            const double y=14.32*std::sin(a),z=-18.+14.32*std::cos(a);
            ring(40.19,43.04,z,.52,i%2?Smoke:Champagne,0,y,10);
            ring(tip-13.91,tip-10.95,z,.56,i%2?Smoke:Champagne,0,y,10);
        }
        for(int j=0;j<p.front;++j)
        {
            const auto port=RotorPort(j,p.front);
            const double radius=p.front<=4?4.12:3.53;
            if(!(p.brake==2 || p.stock==1))
            {
                const double flank=radius*.946;
                for(int i=0;i<8;++i)
                {
                    const double a=i*Circle/8;
                    const double y=port.y+flank*std::sin(a),z=-18.+port.z+flank*std::cos(a);
                    ring(43.04,tip-13.48,z,.36,i%2?Iron:Black,0,y,8);
                }
            }
            for(int i=0;i<5;++i)
            {
                const double x=tip-10.16+i*.27;
                constexpr Color oxide[]={0x463C46,0x715658,0x94735C,0x957D5C,0x887D71};
                ring(x,x+.29,-18+port.z,radius+.16,oxide[i],radius-.21,port.y,20);
            }
        }
    }

    void feedFinish()
    {
        if(kind==4 || kind==6)return;
        if(kind==5)
        {
            // The clasp and inspection plate must leave with the spent box.
            slab(-5.4,9.71,-24.86,-17.4,.52,Seal,.7,-30.44);
            stencil(1.86,-30.98,-21.12,2.78);
            for(int i=0;i<6;++i)
            {
                const double y=-27.91+i*1.82;
                ring(-4.83,-4.18,-12.08,.97,Iron,0,y,12);
                ring(2.46,3.25,-12.08,.97,Iron,0,y,12);
            }
        }
        else if(p.clip==2)
        {
            for(int s:{-1,1})
            {
                for(int i=0;i<12;++i)
                {
                    const double a=i*Circle/12,dx=std::cos(a),dz=std::sin(a);
                    brace(10+3.15*dx,-1.69+3.15*dz,10+4.16*dx,-1.69+4.16*dz,.179,.31,
                        i==0?f.mark:Titanium,s*7.46);
                }
            }
        }
        else if(energy)
        {
            for(int i=0;i<4;++i)
            {
                const double a=-4.85+i*.9;
                tube({9.36,0,a},{9.36,0,a+.316},3.28,3.28,Iron,20,2.95);
            }
        }
        else
        {
            const double low=shortArm?-6.34:kind==2?-7.2:-10.44;
            const double offset=p.clip==1?3.9:p.clip==3?-1.48:0;
            const double y=shortArm?2.09:2.55;
            for(int s:{-1,1})
            {
                const double h=1.84;
                const double a=9.63+offset*.892,b=9.63+offset*.198;
                brace(a,low+h,b,2.12,.73,.239,Black,(y+.27)*s);
                for(int i=0;i<5;++i)
                {
                    const double k=(i+.5)/5.,x=a*(1.-k)+b*k,z=(low+h)*(1.-k)+2.12*k;
                    brace(x-.425,z,x+.425,z,.242,.11,i==0?f.mark:trim,(y+.516)*s);
                }
            }
        }
    }
