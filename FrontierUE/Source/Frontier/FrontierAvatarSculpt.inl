// Port of the project’s Campaign/Scout/HeavySuit.cs. Each joint owns its original
// surface rings, plates and fittings. Positions use HeavyRig's joint space.
    void Torso()
    {
        JointAt(0); // hips
        Loft(Pants,16,R(-.145,.156,.121),R(-.084,.256,.171),R(0,.248,.166),R(.095,.209,.144));
        Loft(Belt,20,R(.029,.248,.176),R(.106,.233,.166));
        Plate(Joint,P(0,.067,.171),.146,.078,.044);
        Plate(Steel,P(0,.065,.196),.109,.052,.015);
        Plate(Rubber,P(0,.065,.206),.07,.027,.008);
        for(int s=-1;s<=1;s+=2)
        {
            for(int j=0;j<3;j++)
            {
                double a=s*(.43+j*.40);
                const FPoint p=P(.245*std::sin(a),.068,.167*std::cos(a));
                Plate(j==1?Iron:Rubber,p,.04,.092,.032,0,a*57);
            }
            Plate(Leather,P(s*.105,.041,-.163),.16,.108,.082,0,-s*16);
            Plate(Belt,P(s*.111,.059,-.205),.152,.063,.026,0,-s*16);
            Plate(Iron,P(s*.119,.043,-.222),.031,.052,.013,0,-s*16);
            Plate(Copper,P(s*.12,.044,-.232),.017,.016,.007,0,-s*16);
        }

        JointAt(1); // chest
        Loft(Shirt,20,R(-.135,.211,.139),R(-.075,.22,.153),R(-.046,.21,.148),
             R(.011,.227,.154),R(.068,.241,.16),R(.18,.296,.188),
             R(.253,.335,.204),R(.338,.306,.16),R(.391,.209,.113));
        Loft(Skin,20,R(.281,.262,.134),R(.353,.288,.151),
            R(.394,.225,.129),R(.44,.14,.104),R(.507,.1,.112,0,.022));
        for(int s=-1;s<=1;s+=2)
        {
            // Trapezius, collarbone and the two arm holes of the tank top.
            Oval(Skin,P(.186*s,.37,.004),.173,.078,.129,-15*s,12);
            Oval(Shirt,P(.139*s,.244,.065),.154,.1,.12,6*s,14);
            Oval(Shirt,P(.145*s,.231,-.067),.152,.136,.104,-10*s,12);
            Oval(Shirt,P(.202*s,.356,0),.067,.104,.155,-9*s);
            for(int d=-1;d<=1;d+=2)
            {
                auto collar=P(.176*s,.424,d*.1);
                auto mid=P(.097*s,.339,d*.16);
                Link(Fabric,collar,mid,.011);
                Link(Fabric,mid,P(0,.31,d*.183),.011);
            }
            Link(Fabric,P(.277*s,.277,-.135),P(.205*s,.01,-.083),.01);
            for (int j=0;j<3;++j) Plate(Joint,P(.19*s,.036*j,.113),.074,.033,.045,-9*s,29*s);
        }
        // Diagonal harness laid over the rib cage, with a matching return on the back.
        for(int s=-1;s<=1;s+=2)
        {
            Plate(Rubber,P(-.036,.136,s*.163),.075,.435,.046,-39,0,s*15);
            Plate(Belt,P(-.036,.136,s*.187),.058,.437,.013,-39,0,s*15);
            Plate(Iron,P(-.102,.06,s*.176),.084,.067,.026,-39,0,s*15);
            Plate(Rubber,P(-.102,.06,s*.191),.056,.039,.011,-39);
            Plate(Joint,P(.145,.337,s*.159),.087,.225,.064,-33,0,-s*28);
            Plate(Belt,P(.148,.337,s*.193),.058,.22,.014,-33,0,-s*28);
            Plate(Iron,P(.125,.305,s*.218),.105,.089,.034,-33);
            Plate(Copper,P(.125,.305,s*.24),.079,.043,.018,-33);
            Plate(Joint,P(.012,.254,s*.203),.093,.104,.041,45);
            Plate(Light,P(.012,.254,s*.227),.066,.07,.012,45);
            Plate(Iron,P(.012,.254,s*.235),.041,.043,.01,45);
            Plate(Light,P(.012,.254,s*.243),.023,.025,.008,45);
            Plate(Joint,P(-.175,-.016,s*.126),.08,.082,.043,-29,-s*29);
            Plate(Copper,P(-.18,-.015,s*.15),.043,.037,.013,-29,-s*29);
            for(int j=0;j<3;j++)
            {
                auto point=P(-.058+.02*j,.116+.023*j,s*(.19+.006*j));
                Plate(Joint,point,.081,.023,.021,-39);
                Plate(Iron,point+P(0,0,s*.011),.044,.012,.004,-39);
            }
        }
        Plate(Belt,P(.201,.451,0),.075,.035,.206,-12);
        Plate(Joint,P(-.164,.143,-.139),.081,.192,.051,18,24,7);
        // The rear plate extends the actuator supply past the shoulder.
        // Twin hot strips and a large open coupler read at mobile TPP scale.
        Plate(Joint,P(.135,.103,-.145),.128,.173,.078,-8,-21,5);
        Plate(Iron,P(.157,.11,-.185),.109,.153,.028,-8,-21,5);
        Plate(Rubber,P(.163,.114,-.202),.086,.135,.014,-8,-21,5);
        for(int s=-1;s<=1;s+=2)
            Plate(Light,P(.165+.02*s,.115,-.217+.008*s),.016,.105,.012,-8,-21,5);
        Plate(Iron,P(.165,.129,-.23),.091,.016,.013,-8,-21);
        Plate(Iron,P(.165,.093,-.23),.091,.016,.013,-8,-21);
        Plate(Iron,P(-.172,.145,-.162),.073,.173,.017,18,24,7);
        Plate(Rubber,P(-.177,.146,-.171),.057,.148,.011,18,24,7);
        for(int i=0;i<5;i++)
        {
            auto p=P(-.164-.0068*i,.104+.021*i,-.179+i*.001);
            Plate(i==4?Light:Steel,p,.045,.009,.009,18,24,7);
        }
        // Ceramic feed to the prosthesis with reinforced collars.
        Link(Joint,P(.035,.235,-.186),P(.171,.198,-.164),.016);
        Link(Joint,P(.169,.199,-.163),P(.306,.296,-.061),.017);
        Link(Amber,P(.142,.206,-.174),P(.166,.2,-.166),.022);
        for(int s=-1;s<=1;s+=2)
        {
            Plate(Joint,P(.015+s*.039,.254+s*.034,-.225),.019,.019,.012,45);
            Plate(Steel,P(.015+s*.039,.254+s*.034,-.233),.009,.009,.006,45);
        }
        // Power umbilical from temple to shoulder.
        for(int i=0;i<3;i++)
        {
            Link(i==1?Copper:Joint,P(.085,.489,-.043+i*.014),P(.134,.408,-.103+i*.016),.009);
            Link(Joint,P(.134,.408,-.103+i*.016),P(.277,.357,-.098+i*.016),.009);
            Plate(Joint,P(.11,.314-i*.022,-.239),.085,.014,.023,-33);
        }
    }

    void Face()
    {
        JointAt(2); // head
        // Contour the jaw and sockets continuously. The lower cheek shades
        // into the short beard, whose edge climbs back up to the temple.
        int chin=Count();
        const int steps=40;
        const auto Arc=[&](double y,double rx,double front,double rear,double cheek,double hairline)
        {
            int n=Count();
            double origin=(front+rear)*.5, depth=(front-rear)*.5;
            for(int j=0;j<steps;j++)
            {
                double a=j*Pi*2/steps;
                double side=std::cos(a), plane=-std::sin(a);
                double x=rx*side, z=origin+depth*plane;
                double brow=std::fmax(0.,1-std::abs(std::abs(x)-.051)*17);
                if(plane>0) z+=cheek*brow;
                auto c=Blend(Skin,Hair,Clamp01((hairline-plane)*4+.41)*Clamp01((plane+.5)*6));
                if(plane>0 && y>.1 && y<.12) c=Blend(Skin,Shade,brow*.79);
                V(P(x,y,z),c);
            }
            if(n!=chin) Connect(n,steps);
        };
        Arc(-.029,.054,.137,.022,0,2);
        Arc(-.017,.078,.151,.002,.003,2);
        Arc(.011,.099,.151,-.02,.004,2);
        Arc(.022,.1,.152,-.033,.006,.88);
        Arc(.047,.104,.151,-.054,.003,.61);
        Arc(.064,.105,.141,-.07,.006,.37);
        Arc(.088,.112,.14,-.096,.012,.29);
        Arc(.097,.113,.139,-.107,.01,.29);
        Arc(.107,.111,.137,-.11,.005,.24);
        Arc(.115,.11,.137,-.112,.003,.19);
        Arc(.127,.11,.146,-.116,.01,.16);
        Arc(.149,.11,.14,-.12,.009,.13);
        Arc(.184,.108,.138,-.123,.003,-1);
        Arc(.228,.093,.111,-.112,0,-1);
        Caps(chin,steps);
        Oval(Lip,P(0,.032,.15),.039,.007,.007);
        for(int s=-1;s<=1;s+=2)
        {
            Oval(Skin,P(s*.113,.093,-.005),.017,.04,.023,6*s);
            Oval(Shade,P(s*.123,.093,.001),.01,.028,.018,9*s);
            // Taper both lids into the eye corners instead of drawing an
            // eyeball above the face. The iris sits against the top lid.
            const auto Eye=[&](FColorCode tint,double radius,double height,double offset)
            {
                int n=Count();
                V(P(s*.044,.11,.137+offset),tint);
                for(int j=0;j<14;j++)
                {
                    double a=2*Pi*j/14, u=radius*std::cos(a);
                    V(P(s*(.044+u),.11+u*.14+height*std::sin(a),
                        .136+offset-u*.43-u*u*5),tint);
                    int k=n+1+j,l=n+1+(j+1)%14;
                    if(s>0) T(n,k,l); else T(n,l,k);
                }
            };
            Eye(Hair,.024,.008,.0001);
            Eye(Bone,.019,.005,.001);
            Eye(Hair,.0068,.006,.002);
            if(s>0) Oval(Light,P(.044,.109,.14),.003,.003,.002);
            else Oval(Ivory,P(-.042,.111,.14),.0014,.0014,.001);
            Link(Hair,P(.016*s,.123,.148),P(.057*s,.135,.134),.008,8,1.21);
            Link(Hair,P(.057*s,.135,.134),P(.09*s,.135,.097),.009,8,.22);
            Link(Hair,P(0,.034,.157),P(.041*s,.03,.152),.0016);
            Link(Hair,P(0,.048,.15),P(.038*s,.044,.144),.006,8,1.18);
            Link(Hair,P(.038*s,.044,.144),P(.054*s,.021,.139),.007,8,1.08);
            Oval(Shade,P(.019*s,.071,.151),.011,.009,.011);
            Oval(Hair,P(.014*s,.067,.159),.007,.0035,.006);
        }
        Loft(Skin,12,R(.062,.011,.012,0,.148),R(.074,.019,.021,0,.153),
            R(.087,.015,.022,0,.148),R(.115,.012,.017,0,.139),R(.143,.015,.012,0,.13));
        // Cropped hair with a satin fade and swept crown.
        Loft(Fade,20,R(.076,.065,.042,0,-.078),R(.113,.108,.093,0,-.048),
            R(.17,.117,.123,0,-.015),R(.222,.106,.128),R(.249,.076,.086));
        Loft(Hair,20,R(.183,.115,.135,0,.008),R(.21,.113,.141,0,.006),
            R(.236,.1,.123,-.007,.014),R(.25,.065,.085,-.015,.024),R(.256,.034,.037,-.02,.026));
        for(int j=-6;j<=6;j++)
            Link(j==4?Steel:Hair,P(j*.015,.205-.0006*j*j,.135-.0015*j*j),
                P(j*.013-.019,.257-.0005*j*j,.071),.01,7,.38);
        // Temple plate, cheekbone conductor, and visible rear neural port.
        Plate(Joint,P(.111,.134,.042),.016,.058,.061,4,0,-18);
        Link(Copper,P(.115,.154,.056),P(.098,.092,.089),.005);
        Link(Joint,P(.098,.092,.089),P(.067,.074,.128),.005);
        Link(Joint,P(.067,.074,.128),P(.09,.045,.092),.004);
        Link(Joint,P(.09,.045,.092),P(.083,.001,.093),.005);
        Link(Light,P(.071,.077,.126),P(.079,.081,.117),.003);
        Link(Shade,P(-.059,.159,.13),P(-.039,.122,.146),.0026);
        Link(Light,P(.114,.127,.042),P(.123,.127,.042),.01,12);
        Link(Joint,P(.112,.078,-.026),P(.085,.034,-.062),.01);
        Link(Copper,P(.086,.034,-.062),P(.097,-.017,-.053),.009);
        Plate(Joint,P(0,.041,-.1),.07,.106,.037);
        for(int i=0;i<3;i++)
            Plate(i==1?Light:Iron,P(0,.012+i*.023,-.121),.045,.012,.009);
    }

    void Arms()
    {
        JointAt(6); // arm[0]
        // Organic shoulder, biceps, triceps and inner elbow.
        Loft(Skin,14,R(-.389,.057,.055,-.053),R(-.322,.089,.083,-.055),
            R(-.247,.118,.116,-.055),R(-.138,.135,.134,-.041),
            R(-.071,.121,.137,-.021),R(.035,.112,.109));
        Oval(Skin,P(-.029,.004,0),.153,.142,.159,15,16);
        Oval(Skin,P(-.046,-.196,.065),.105,.137,.089,-7,14);
        Oval(Skin,P(-.064,-.15,-.071),.098,.162,.088,-18,14);
        Oval(Skin,P(-.117,-.196,-.007),.065,.122,.076,-9,12);
        JointAt(7); // elbow[0]
        Loft(Skin,16,R(-.321,.06,.058,-.015),R(-.235,.073,.079,-.014),
            R(-.132,.108,.103,-.017),R(-.071,.108,.114,-.01),
            R(-.025,.098,.103),R(.05,.063,.066));
        Oval(Skin,P(-.058,-.103,.041),.064,.124,.076,-6,12);
        Link(Copper,P(-.014,-.25,0),P(-.014,-.21,0),.087,16,1.08);
        Link(Rubber,P(-.014,-.307,0),P(-.014,-.249,0),.078,16,1.1);
        Plate(Iron,P(-.093,-.263,0),.025,.063,.087);
        JointAt(14); // arm[1]
        Link(Joint,P(.055,-.365,0),P(0,.057,0),.101,12,1.23);
        for(int s=-1;s<=1;s+=2)
        {
            Link(Steel,P(.069,-.295,.085*s),P(.049,-.074,.094*s),.029,9);
            Link(Joint,P(.063,-.213,.09*s),P(.045,-.074,.097*s),.042,10);
            Plate(Bone,P(.047,-.183,.115*s),.128,.185,.048,10,0,-s*6);
        }
        Plate(Bone,P(.145,-.187,.001),.079,.209,.18,11);
        Plate(Iron,P(.181,-.192,0),.019,.119,.105,11);
        Plate(Light,P(.19,-.192,0),.014,.072,.021,11);
        Link(Joint,P(.02,-.107,0),P(.02,.007,0),.179,16);
        Link(Light,P(.02,-.102,0),P(.02,-.087,0),.181,20);
        Loft(Amber,16,R(-.087,.185,.186,.02),R(-.017,.19,.193,.02),
            R(.064,.174,.174,.02),R(.12,.134,.142,.02),
            R(.147,.069,.079,.02));
        for(int i=-1;i<=1;i++)
        {
            Plate(Ivory,P(.196-.009*i*i,.008,.052*i),.024,.119,.024,9,0,-34);
            Plate(Ivory,P(.072+i*.042,.015,-.179+.016*i),.024,.133,.02,-26,-16);
            Plate(Ivory,P(.089+i*.04,.011,.175-.017*i),.023,.114,.02,25,18);
        }
        Link(Joint,P(.166,.056,-.02),P(.187,.083,-.027),.009,6);
        Plate(Iron,P(.027,.137,0),.104,.036,.155);
        for(int j=0;j<4;j++) Plate(Joint,P(.022,.157,-.045+j*.031),.081,.01,.018);
        JointAt(15); // elbow[1]
        Link(Joint,P(-.079,0,0),P(.102,0,0),.108,18);
        Link(Steel,P(.1,0,0),P(.123,0,0),.085,18);
        Link(Light,P(.12,0,0),P(.132,0,0),.07,20);
        Link(Joint,P(.131,0,0),P(.146,0,0),.052,18);
        Link(Copper,P(.145,0,0),P(.15,0,0),.027,10);
        Loft(Joint,12,R(-.337,.069,.067,.015),R(-.234,.094,.09,.012),
            R(-.141,.127,.127,.005),R(-.04,.104,.096));
        for(int i=0;i<6;i++)
        {
            double a=i*60;
            const FPoint p=FFrame(0,a,0).Rotate(P(0,0,1))*.105;
            Plate(i==3?Iron:Bone,p+P(.011,-.154,0),.098,.168,.041,0,a,-9);
            if(i%2==0) Plate(Joint,p*1.24+P(.011,-.15,0),.044,.101,.013,0,a,-9);
        }
        Link(Amber,P(.015,-.271,0),P(.015,-.235,0),.097,14,1.13);
        Link(Light,P(.015,-.288,0),P(.015,-.272,0),.089,14);
        for(int i=0;i<2;++i)
        {
            JointAt(8+i*8); // hand[i]
            double s=i==0?-1:1;
            Oval(i==1?Joint:Rubber,P(0,-.066,0),.068,.085,.075);
            Plate(i==1?Bone:Belt,P(.05*s,-.062,0),.035,.09,.111,6*s);
            for(int j=0;j<4;++j)
            {
                double z=(j-1.5)*.031;
                Plate(i==1?Steel:Shirt,P(.018*s,-.115,z),.086,.049,.03,18*s);
                Plate(i==1?Iron:Rubber,P(-.037*s,-.096,z),.044,.067,.029,-23*s);
            }
            Link(i==1?Iron:Belt,P(0,-.02,.05),P(-.044*s,-.076,.06),.029);
        }
    }

    void Legs()
    {
        for(int i=0;i<2;i++)
        {
            double s=i==0?-1:1;
            JointAt(3+i*8); // thigh[i]
            Loft(Pants,16,R(-.504,.096,.107,.022*s),R(-.411,.117,.128,.021*s),
                R(-.304,.125,.142,.017*s,.01),R(-.198,.146,.158,.014*s,.011),
                R(-.094,.148,.169),R(.033,.125,.132));
            for(int j=0;j<2;j++)
            {
                double y=-.13-.162*j,r=.154-j*.014;
                Loft(Belt,14,R(y-.024,r,r+.023,.013*s),R(y+.024,r+.004,r+.027,.013*s));
                Plate(Iron,P(.104*s,y,.13),.061,.059,.026,0,37*s);
            }
            Plate(Fabric,P(.156*s,-.214,.004),.095,.239,.211,0,0,6);
            Plate(Shirt,P(.195*s,-.152,.009),.039,.094,.216,0,0,6);
            Plate(Leather,P(.212*s,-.178,.003),.021,.088,.063);
            Plate(Rubber,P(.02*s,-.448,.098),.205,.198,.089);
            Plate(Bone,P(.02*s,-.448,.144),.181,.172,.058);
            Plate(Iron,P(.02*s,-.502,.173),.099,.023,.015);
            JointAt(4+i*8); // calf[i]
            Loft(Shirt,12,R(-.482,.087,.087),R(-.311,.098,.104,0,-.02),
                R(-.157,.119,.122,0,-.021),R(.015,.094,.103));
            Link(Rubber,P(0,-.443,0),P(0,-.133,-.015),.11,12,1.19);
            Plate(Joint,P(0,-.257,-.122),.126,.207,.048,0,0,-5);
            Plate(Iron,P(0,-.25,-.148),.061,.186,.021,0,0,-5);
            Plate(Amber,P(0,-.25,-.16),.022,.125,.011,0,0,-5);
            Plate(Iron,P(0,-.26,.09),.164,.263,.062,0,0,6);
            Plate(Bone,P(0,-.263,.126),.129,.214,.032,0,0,6);
            Plate(Amber,P(0,-.267,.148),.023,.16,.013,0,0,6);
            for(int k=0;k<2;k++)
            {
                double y=-.169-k*.194;
                Link(Belt,P(0,y-.023,-.01),P(0,y+.024,-.01),.133-k*.015,12);
                Plate(Iron,P(s*(.132-k*.015),y,0),.03,.063,.086);
            }
            JointAt(5+i*8); // foot[i]
            Plate(Rubber,P(0,-.129,.064),.232,.062,.363);
            Plate(Joint,P(0,-.092,.06),.226,.034,.359);
            Plate(Belt,P(0,-.038,.037),.215,.126,.287);
            Plate(Iron,P(0,-.054,.169),.217,.083,.146,0,0,8);
            Plate(Joint,P(0,-.036,-.081),.223,.138,.073);
            Plate(Amber,P(0,-.045,-.122),.091,.016,.012);
            Plate(Light,P(0,-.045,-.129),.065,.009,.007);
            for(int j=0;j<6;j++)
                Plate(Joint,P(0,-.157,-.087+j*.058),.209,.009,.031);
            for(int j=0;j<3;j++)
                Plate(Rubber,P(0,.002+j*.022,.143-j*.022),.169,.032,.026,0,0,34);
        }
        JointAt(17); // flap
        Loft(Sash,10,R(-.26,.026,.098,.041,-.039),
            R(-.119,.036,.113,.047,-.014),R(0,.041,.063));
        Oval(Sash,P(.009,-.015,0),.062,.054,.078);
        JointAt(18); // tip
        Loft(Sash,10,R(-.214,.009,.052,.013,-.021),
            R(-.107,.019,.099,.01,-.023),R(.016,.026,.096));
        for(int j=0;j<3;j++) Plate(Ivory,P(.03,-.075+j*.034,-.015),.009,.017,.146,0,0,22);
        for(int j=-2;j<=2;j++)
            Link(Sash,P(.01,-.154,-.014+j*.031),P(.012,-.275+std::abs(j)*.032,-.052+j*.039),.014,5,.3);
    }
