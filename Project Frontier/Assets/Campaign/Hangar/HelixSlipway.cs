namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class HelixWorld
{
    sealed partial class Slipway
    {
        static readonly string[] Names={
            "Approach lights","Service cradle","Freight pods","Rock belt","Gyroscope",
            "Solar farm","Habitat fragment","Fleet remains","Magnetic couplers","Helix"
        };
        static readonly int[] Both={-1,1};
        public void Construct(int index)
        {
            float a=index*50;
            float b=index==ColonyPath.Count-1?ColonyPath.End:a+50;
            float z=a+25;
            Rails(index==0?-18:a,b,index);
            Bake("Helix | "+Names[index%Names.Length]);
            Debris(a,b);
            Bake("Helix | drift fragments",1);
            switch(index%10)
            {
                case 0:
                    // Leave the central approach and the ascending shuttle clear.
                    Cruiser(P(-43,6,36),-21,-11,13,1.10f,false);
                    Cruiser(P(46,-6,57),27,-5,-16,.73f,true);
                    Gantry(-1,15);Gantry(1,38);
                    Bake("Helix | broken prow");
                    Rock(P(28,9,37),4.3f,-3.3f);
                    break;
                case 1:
                    Bay(-1,z-8);Bay(1,z+9);
                    Cruiser(P(-49,31,86),61,29,39,.63f,true);
                    Bake("Helix | service berths");
                    Drone(-1,z-8);Drone(1,z+9);
                    break;
                case 2:
                    for(int i=0;i<4;i++)Containers(i%2==0?1:-1,z-16+i*11);
                    Cruiser(P(38,13,141),-5,24,-19,.72f,false);
                    Bake("Helix | lost cargo");
                    break;
                case 3:
                    for(int i=0;i<9;i++)
                    {
                        int s=i%2==0?1:-1;
                        float size=R(5,12);
                        Rock(Side(s,R(-6,13),z-21+i*5.25f,size+R(7,22)),size,s*R(.92f,3.8f));
                    }
                    break;
                case 4:
                    foreach(int s in Both)
                    {
                        Gantry(s,z-16);
                        Gantry(s,z+16);
                    }
                    Bake("Helix | suspended yokes");
                    Wheel(P(0,0,z),35,7,9,steel,4.6f);
                    Wheel(P(0,0,z),30,-12,-6,hull,-6.8f);
                    break;
                case 5:
                    for(int j=0;j<3;j++)
                    {
                        int s=j==1?-1:1;
                        Solar(Side(s,6+j*2,z-16+j*16,19),s*(12+j*11),j*27-20,1);
                    }
                    Cruiser(P(-59,-12,282),23,12,31,.94f,true);
                    Bake("Helix | collector wings");
                    break;
                case 6:
                    foreach(int s in Both)
                    {
                        for(int j=0;j<4;j++)Habitat(s,z-18+12*j);
                        Solar(Side(s,16,z,21),s*61,-20,.73f);
                    }
                    Bake("Helix | torn habitat");
                    Drone(1,z+6);
                    break;
                case 7:
                    Cruiser(P(46,8,z+12),-18,12,41,.93f,false);
                    Cruiser(P(-42,-9,z-15),7,-19,-22,.73f,true);
                    Cruiser(P(-13,40,z+5),70,-8,-28,1.45f,false);
                    Bake("Helix | frigates");
                    Rock(P(-37,13,z+11),6.2f,3.1f);
                    break;
                case 8:
                    for(int j=0;j<3;j++)
                    {
                        int s=j%2==0?1:-1;
                        Bay(s,z-16+16*j);
                        Gantry(-s,z-16+16*j);
                    }
                    Bake("Helix | coupling rakes");
                    Drone(-1,z);Drone(1,z+16);
                    break;
                case 9:
                    foreach(int s in Both)
                    {
                        for(int i=0;i<3;i++)Coil(s,z-18+18*i,i);
                        Cruiser(P(s*56,-8,z+13),s*9,13,s*35,1.04f,s>0);
                    }
                    Bake("Helix | twin spirals");
                    // The gate hangs beyond the apron and leaves the exit corridor free.
                    Wheel(P(0,5,b+30),31,13,0,ceramic,-3.3f);
                    Wheel(P(0,5,b+30),25,-11,0,steel,6.1f);
                    break;
            }
        }

        void Rails(float a,float b,int index)
        {
            foreach(int s in Both)
            {
                for(float z=a;z<b;z+=2)
                {
                    Vector3 u=Side(s,0,z),v=Side(s,0,z+2);
                    var p=(u+v)*.5f;
                    var tangent=(v-u)*.5f;
                    var outX=X*s;
                    Bar(p+outX*.54f-Y*.64f,outX*.56f,Y*.66f,tangent,gunmetal);
                    Bar(p+outX*.42f+Y*.104f,outX*.41f,Y*.12f,tangent,steel);
                    Bar(p+outX*.15f+Y*.243f,outX*.094f,Y*.027f,tangent,z%6==0?amber:mint);
                    Bar(p+outX*.19f+Y*.87f,outX*.093f,Y*.073f,tangent,gunmetal);
                    if(z%4!=0)continue;
                    Box(u+outX*.19f+Y*.64f,.34f,1.34f,.39f,coal);
                    Box(u+outX*.19f+Y*1.35f,.32f,.11f,.36f,z%12==0?amber:ice);
                    Box(u+outX*.19f+Y*.815f,.36f,.23f,.405f,gold);
                    if(z%8!=0)continue;
                    Beam(u+outX*.4f-Y*1.31f,u+outX*4.4f-Y*.42f,.38f,steel);
                    Box(u+outX*2-Y*.42f,4.9f,.28f,2.4f,gunmetal);
                    Box(u+outX*4.33f-Y*.22f,.16f,.19f,2.4f,hazard);
                }
                float mark=index*50+4;
                var c=Side(s,2.35f,mark,1.3f);
                Box(c,2.38f,4.92f,1,gunmetal);
                Panel(c-Z*.53f,X*1.07f,Y*2.15f,coal);
                Panel(c-Z*.56f+Y*1.76f,X*1.07f,Y*.12f,mint);
                Panel(c-Z*.56f-Y*1.38f,X*1.07f,Y*.32f,hazard);
                Digit(c-Z*.56f-X*.437f+Y*.43f,(index+1)/10);
                Digit(c-Z*.56f+X*.437f+Y*.43f,(index+1)%10);
                Box(c+Y*2.68f,.42f,.37f,.42f,beacon);
            }
        }
        static readonly int[] symbols={63,6,91,79,102,109,125,7,127,111};
        void Digit(Vector3 c,int index)
        {
            for(int k=0;k<7;k++)
            {
                if((symbols[index]&(1<<k))==0)continue;
                bool h=k==0||k==3||k==6;
                float x=h?0:k<3?.28f:-.28f;
                float y=k==0?.58f:k==3?-.58f:k==6?0:k==1||k==5?.29f:-.29f;
                Panel(c+P(x,y,0),X*(h?.26f:.055f),Y*(h?.055f:.264f),ice);
            }
        }

        void Gantry(int s,float z)
        {
            var c=Side(s,0,z,2.88f);var outX=X*s;
            Box(c+Y*4,2.35f,18,3.4f,gunmetal);
            for(int j=-1;j<=1;j+=2)
            {
                var p=c+Z*j*1.39f;
                Box(p+Y*5,2.68f,17,.4f,hull);
                Beam(p+Y*4,p+outX*8.6f+Y*12,.62f,copper);
                Beam(p+Y*8,p-outX*1.56f+Y*12,.75f,gold);
                Box(p+Y*12+outX*4,13.2f,.77f,.66f,steel);
            }
            Box(c+outX*9.6f+Y*12,2.3f,1.4f,3.93f,hazard);
            Box(c+outX*9.6f+Y*12.98f,.39f,.48f,.39f,beacon);
            for(int i=0;i<5;i++)Box(c-outX*1.23f+Y*(1.9f+i*1.59f),.14f,.22f,1.93f,i==0?amber:ice);
            Cylinder(c+Y*13,c+Y*17,.12f,.09f,steel,6);
            Box(c+Y*17,.25f,.31f,.25f,beacon);
        }
        void Bay(int s,float z)
        {
            Vector3 p=Side(s,3.73f,z,8.52f);
            var toward=-X*s;
            Cylinder(p-toward*10,p,6.65f,6.35f,steel,16,true);
            Cylinder(p+X*s*5,p+X*s*4.24f,6.86f,6.86f,hazard,16);
            Hoop(p+toward*.06f,Z,Y,5.92f,5.92f,coal,24);
            Hoop(p+toward*.08f,Z,Y,5.54f,.39f,amber,32,8);
            Hoop(p+toward*.15f,Z,Y,4.84f,.82f,gunmetal,24,4);
            Hoop(p+toward*.18f,Z,Y,3.82f,.12f,lilac,32);
            for(int j=0;j<6;j++)
            {
                float t=PI*j/3;
                var axis=Y*Sin(t)+Z*Cos(t);
                Beam(p+axis*4.44f,p+axis*3.1f+toward*1.51f,.41f,steel);
                Beam(p+axis*3.1f+toward*1.51f,p+axis*2.36f+toward*1.51f,.58f,gold);
            }
            Cylinder(p,p+toward*1.2f,1.81f,1.37f,gunmetal,14,true);
            Hoop(p+toward*1.25f,Z,Y,1.22f,.24f,mint,24,4);
            var baseP=Side(s,-1.46f,z);
            Beam(baseP,p-Y*4.92f,1.91f,steel);
        }
        void Drone(int s,float z)
        {
            var pivot=Side(s,4.31f,z,4.55f);
            var side=X*s;
            Box(Vector3.zero,1.34f,1.18f,1.8f,steel);
            Box(Y*.58f,1.55f,.34f,2.16f,gold);
            Box(Z*-.95f,.95f,.54f,.27f,coal);
            Box(Z*-1.09f,.69f,.22f,.07f,mint);
            foreach(int j in Both)
            {
                var thrusterP=Z*j*1.15f;
                Cylinder(thrusterP-Y*.54f,thrusterP+Y*.47f,.44f,.56f,gunmetal,8,true);
                Cylinder(thrusterP-Y*.58f,thrusterP-Y*.38f,.46f,.46f,mint,8,true);
                var elbow=side*1.13f+Z*j*.57f+Y*.67f;
                Beam(Z*j*.66f,elbow,.19f,gold);
                Beam(elbow,side*1.65f+Z*j*.17f,.11f,hull);
            }
            Box(side*1.67f,.33f,.34f,.56f,coal);
            Beam(side*1.84f,side*3.14f,.088f,arc);
            for(int j=0;j<11;j++)
            {
                Vector3 p=side*3.04f+P(R(-.36f,.16f),R(-.12f,.12f),R(-.27f,.27f));
                Beam(p,p+P(R(-.56f,.56f),R(-.62f,.72f),R(-.73f,.73f)),.029f,j%2==0?ember:arc);
            }
            Bake("Helix | repair tender",1,pivot,default,0,true);
        }

        void Containers(int s,float z)
        {
            Vector3 p=Side(s,-1.7f,z,7);
            Box(p,12,1.43f,10.36f,gunmetal);
            Beam(p-X*7*s,p+Y*1.65f-X*s*4.4f,1.55f,gold);
            for(int j=0;j<3;j++)
            for(int k=0;k<3;k++)
            {
                if(j>0 && R(0,1)<.23f)continue;
                Vector3 c=p+Y*(2.18f+j*3)+Z*(k-1)*3.14f+X*s*(j*.44f);
                Box(c,8.7f,2.95f,3,steel);
                Box(c-X*s*4.36f,.12f,2.76f,2.79f,coal);
                Box(c-X*s*4.46f,.15f,2.58f,2.55f,(j+k)%2==0?copper:ceramic);
                for(int l=-2;l<=2;l++)
                    Box(c-X*s*4.61f+Z*l*.44f,.14f,2.01f,.14f,gunmetal);
                Box(c-X*s*4.58f+Y*.98f,.15f,.14f,2.21f,amber);
                for(int l=-1;l<=1;l++)Box(c+X*l*3.48f,.29f,3.01f,3.08f,coal);
            }
        }
        void Solar(Vector3 c,float bank,float yaw,float scale)
        {
            var q=Quaternion.Euler(0,yaw,bank);
            var u=q*X*scale; var v=q*Y*scale;var normalAxis=q*Z*scale;
            Beam(c-v*12,c+v*12,.56f,steel);
            for(int j=-2;j<=2;j++)
            {
                var a=c+v*(j*4.05f);
                Beam(a-u*10,a+u*10,.42f,gold);
                foreach(int s in Both)
                {
                    var p=a+u*(s*5.31f);
                    Bar(p,u*4.93f,v*1.96f,normalAxis*.105f,steel);
                    Panel(p-normalAxis*.126f,u*4.77f,v*1.8f,cell);
                    Panel(p+normalAxis*.126f,u*4.77f,v*1.8f,cell);
                    for(int i=-1;i<=1;i++)Beam(p+u*2.39f*i-v*1.86f,p+u*2.39f*i+v*1.86f,.29f,gunmetal);
                }
            }
            Cylinder(c-v*1.2f,c+v*1.2f,1.29f,1.29f,hazard,9,true);
            Beam(c-normalAxis*3-Y*17,c,1.56f,coal);
        }
        void Habitat(int s,float z)
        {
            Vector3 p=Side(s,R(2,7),z,8.14f);
            var q=Quaternion.Euler(R(-9,9),R(-18,18),R(-23,23));
            var u=q*X*s;var v=q*Y;var w=q*Z;
            Cylinder(p-u*4,p+u*5,4.51f,4.12f,hull,12,true);
            Cylinder(p-u*4,p-u*3.5f,4.62f,4.61f,ceramic,12);
            Hoop(p-u*4.06f,w,v,4.21f,1.12f,glass,24);
            Hoop(p-u*4.1f,w,v,4.03f,.46f,amber,32,2);
            Hoop(p-u*4.13f,w,v,2.94f,.33f,coal,32);
            Cylinder(p-u*4.21f,p-u*4.91f,2.35f,1.99f,steel,12,true);
            Hoop(p-u*4.98f,w,v,1.7f,.17f,ice,24,3);
            Bar(p+v*4.48f,u*1.8f,v*.95f,w*1.91f,gunmetal);
            Beam(p+v*5,p+v*8,.14f,hull);
            Beam(p+v*7-w*1.19f,p+v*7+w*1.19f,.15f,steel);
            Beam(p+u*2,p+u*4+v*5+w*5,.76f,gold);
        }

        // Two irregularly separated halves: a stripped keelframe with broken
        // skin panels, and a stern with three staggered annular engine bells.
        void Cruiser(Vector3 p,float yaw,float pitch,float roll,float size,bool stern)
        {
            var q=Quaternion.Euler(pitch,yaw,roll);
            var u=q*X*size; var v=q*Y*size;var w=q*Z*size;
            if(stern)w=-w;
            Vector3 Spoke(float a)=>u*Cos(a)*8.71f+v*Sin(a)*5.34f;
            for(int j=0;j<12;j++)
            {
                var sa=Spoke((j+.5f)*PI/6);var sb=Spoke((j+1.5f)*PI/6);
                float jagA=R(-18,-10),jagB=R(-17,-9);
                Color32 coat=j%4==0?ceramic:hull;
                Face(p+w*jagA+sa,p+w*jagB+sb,p-w*5+sb,p-w*5+sa,coat);
                Face(p-w*5+sa,p-w*5+sb,p+w*4+sb,p+w*4+sa,j%3==0?gold:steel);
                Face(p+w*4+sa,p+w*4+sb,p+w*10+sb*.82f,p+w*10+sa*.82f,coat);
                Face(p+w*10+sa*.82f,p+w*10+sb*.82f,p+w*17+sb*.61f,p+w*17+sa*.61f,hull);
                Face(p+w*17,p+w*17+sa*.61f,p+w*17+sb*.61f,p+w*17+sb*.61f,gunmetal);
                Beam(p+w*(jagA-1)*1.11f+sa,p+w*4+sa,.31f,gunmetal);
                Beam(p+w*jagA+sa,p+w*(jagB+1)+sb,.43f,coal);
                for(int k=-1;k<=1;k++)
                {
                    var c=p+w*(k*2.31f)+(sa+sb)*.516f;
                    Beam(c-(sb-sa)*.36f,c+(sb-sa)*.36f,.24f,j%2==0?ice:gunmetal);
                }
                var e=p+sa*.53f+w*R(-24,-14);
                Beam(p+sa*.52f-w*4,e,.58f,j%3==0?copper:steel);
                Beam(e,e+sa*.12f-w*R(.31f,2.1f),.2f,steel);
            }
            Cylinder(p-w*18,p-w*7,3.34f*size,4.69f*size,coal,12,true);
            Hoop(p-w*18.1f,u,v,3.1f,.21f,beacon,24,3);
            Hoop(p-w*18.2f,u,v,2.47f,.85f,steel,24,4);
            var top=p+v*5.26f+w*2;
            Bar(top,u*3.8f,v*1.34f,w*6.32f,gunmetal);
            Bar(top+v*1.58f,u*3.1f,v*.71f,w*4.45f,hull);
            Bar(top+v*2.21f+w*1.02f,u*2.81f,v*.54f,w*3.19f,glass);
            Bar(top+v*2.93f+w*1.02f,u*3.0f,v*.26f,w*3.54f,steel);
            for(int i=-4;i<=4;i++)Bar(top+v*2.33f+w*4.23f+u*(i*.61f),u*.22f,v*.16f,w*.06f,amber);
            Beam(top,top+v*7.7f-w*1.03f,.25f,steel);
            Bar(top+v*7.7f-w*1.03f,u*.17f,v*.19f,w*.17f,beacon);
            foreach(int s in Both)
            {
                var side=p+u*s*8.01f;
                Face(side+w*8,side-w*9,side+u*s*8.2f-w*13+v*2,side+u*s*6.1f-w*3+v*2,ceramic);
                Beam(side+w*8,side+u*s*6.1f-w*3+v*2,.68f,gold);
                Bar(side+v*.31f-w*3.2f,u*1.38f,v*1.37f,w*8.68f,steel);
                for(int j=0;j<5;j++)
                    Bar(side+u*s*1.35f+w*(j*2.81f-9.17f),u*.2f,v*.89f,w*.82f,gunmetal);
            }
            if(stern)
            {
                for(int j=-1;j<=1;j++)
                {
                    var c=p+w*17+u*j*3.47f;
                    Cylinder(c,c+w*2.3f,1.74f*size,1.43f*size,coal,12,true);
                    Hoop(c+w*2.4f,u,v,1.41f,.24f,steel,24);
                    Hoop(c+w*2.49f,u,v,1.09f,.18f,j<0?coal:lilac,24);
                }
            }
            else
            {
                Bar(p+w*18,u*3.33f,v*1.6f,w*2.11f,steel);
                Beam(p+w*19,p+w*26,.41f,hull);
                Bar(p+w*26,u*.28f,v*.28f,w*.28f,beacon);
            }
        }
        void Rock(Vector3 pivot,float r,float speed)
        {
            var upper=new Vector3[11];var lower=new Vector3[11];
            var tilt=Quaternion.Euler(R(-30,30),R(-70,70),R(-25,25));
            for(int j=0;j<=6;j++)
            {
                float b=PI*(j/6f-.5f);
                for(int k=0;k<10;k++)
                {
                    float a=PI*k*.2f;
                    float m=R(.77f,1.14f);
                    upper[k]=tilt*P(Cos(b)*Cos(a)*m,Sin(b)*.81f,Cos(b)*Sin(a)*m*.91f)*r;
                }
                upper[10]=upper[0];
                if(j>0)for(int k=0;k<10;k++)
                {
                    var c=C((byte)R(100,145),(byte)R(97,128),(byte)R(118,147),126);
                    Face(lower[k],lower[k+1],upper[k+1],upper[k+1],c);
                    Face(lower[k],upper[k+1],upper[k],upper[k],c);
                }
                var tmp=lower;lower=upper;upper=tmp;
            }
            for(int j=0;j<6;j++)
            {
                var axis=Quaternion.Euler(R(-80,80),R(0,360),0)*X;
                var point=axis*r*R(1.47f,2.08f);
                Bar(point,X*r*.047f,Y*r*.062f,Z*r*.093f,C(131,115,137,126));
            }
            Bake("Helix | tumbling rubble",0,pivot,P(R(-1,1),R(-1,1),R(.25f,.76f)).normalized,speed);
        }
        void Debris(float start,float end)
        {
            foreach(int s in Both)
            for(int j=0;j<66;j++)
            {
                float z=R(start,end);
                var p=Side(s,R(-29,27),z,R(5,44));
                var q=Quaternion.Euler(R(-80,80),R(0,360),R(-60,60));
                float a=R(.048f,.72f);
                Bar(p,q*X*a,q*Y*(a*.62f),q*Z*(a*1.58f),j%9==0?gold:j%13==0?ice:j%3==0?steel:gunmetal);
                if(j%8==0)Beam(p,p+q*Z*a*5,.09f,steel);
            }
        }
        void Wheel(Vector3 pivot,float radius,float pitch,float yaw,Color32 shell,float speed)
        {
            var q=Quaternion.Euler(pitch,yaw,0);
            var x=q*X;var y=q*Y;var axis=q*Z;
            for(int k=0;k<48;k++)
            {
                float a=k*PI/24,b=(k+1)*PI/24;
                var u=x*Cos(a)+y*Sin(a);var v=x*Cos(b)+y*Sin(b);
                var centre=(u+v)*.5f*radius;
                var along=(v-u)*.485f*radius;
                Bar(centre,along,(u+v)*.39f,axis*1.48f,(k%6==0)?hazard:shell);
                Bar(centre-axis*1.56f,along*.84f,(u+v)*.22f,axis*.16f,coal);
                Bar(centre-axis*1.76f,along*.72f,(u+v)*.06f,axis*.08f,k%6==0?amber:mint);
                if(k%3==0)
                    Bar(centre+(u+v)*.63f,along*.51f,(u+v)*.42f,axis*2.14f,gunmetal);
            }
            Hoop(axis*-1.54f,x,y,radius-1.11f,.32f,lilac,96,8);
            Bake("Helix | capture ring",0,pivot,axis,speed);
        }
        void Coil(int s,float z,int k)
        {
            var c=Side(s,4,z,6);
            Cylinder(c-Y*9,c+Y*11,2.86f,2.15f,steel,12,true);
            for(int i=0;i<5;i++)
            {
                var p=c+Y*(i*3.8f-6.15f);
                Cylinder(p,p+Y*.92f,3.78f,3.78f,coal,12,true);
                Cylinder(p+Y*.39f,p+Y*.62f,3.84f,3.84f,i%2==0?mint:lilac,12);
            }
            for(int j=0;j<2;j++)
            {
                Vector3 Spiral(float t)=>c+P(Cos(t),t*.382f-1,Sin(t))*4.09f;
                float phase=j*PI+k;
                for(int i=0;i<26;i++)
                {
                    float t=i*.38f+phase;
                    var a=Spiral(t)-Y*(phase*1.562f);
                    var b=Spiral(t+.38f)-Y*(phase*1.562f);
                    Beam(a,b,.32f,j==0?ceramic:copper);
                }
            }
            Beam(c-Y*5,Side(s,-.75f,z),1.69f,steel);
        }
    }
}
}
