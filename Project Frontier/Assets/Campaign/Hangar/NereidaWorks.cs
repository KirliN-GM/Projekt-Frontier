namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class NereidaWorld
{
    sealed partial class Works
    {
        static readonly string[] Names={
            "Shaft of light","Pump house","Dormitories","Clarifiers","The hydraulic press",
            "Transport wreck","Dynamo gallery","Dam crest","Colony network","Spillway"
        };
        int zone;
        float z0,z1;

        public void Build(int n)
        {
            zone=n;z0=n==0?-20:n*50;z1=n==9?526:n*50+50;
            Deck();
            if(n==0||n==9)Dock(n==0?-7.55f:505);
            if(n==9){Island(-9,466);Island(9,466);Island(0,484);RotorFloor(474,6.6f);}
            if(n==4) RotorFloor(225,8.65f);
            Bake("Nereida | "+Names[n]);
            Cliffs();
            for(int s=-1;s<=1;s+=2)
            {
                Embankment(s);
                switch(n)
                {
                    case 0:
                        Falls(s,s<0?22:34,s<0?13:9,27);
                        Reservoir(s,9,3.8f); Reservoir(s,43,5.6f);
                        break;
                    case 1:
                        for(int j=0;j<3;j++)
                            Reservoir(s,56+j*17,j==1?12:8.2f);
                        break;
                    case 2:
                        Dormitories(s);break;
                    case 3:
                        Settler(s,161); Settler(s,186); break;
                    case 4:
                        Ram(s,212); Ram(s,238); Falls(s,225,6,14); break;
                    case 5:
                        if(s<0) Wreck();else { Falls(s,267,13,16); Salvage(289); }
                        break;
                    case 6:
                        Reservoir(s,303,7); Reservoir(s,347,7);
                        break;
                    case 7:
                        Dam(s);break;
                    case 8:
                        Network(s);break;
                    case 9:
                        Falls(s,456,8,21); Falls(s,491,12,25);
                        Ram(s,465); Ram(s,485);break;
                }
                Bake("Nereida | "+Names[n]+(s<0?" west":" east"));
            }
            if(n==0 || n==9) EndCap(n==0?-25:528);
            if(n==9 || n==4)
            {
                float z=n==9?474:225;
                TurbineFrame(P(0,17,z),X,Z,-Y,10);
                Blades(P(0,16.75f,z),X,Z,-Y,9.3f,-11,true);
            }
            if(n==6)
            {
                for(int s=-1;s<=1;s+=2)
                for(int j=0;j<3;j++)
                {
                    float z=312+j*13;
                    var centre=At(s,5.25f,z,3.5f);
                    TurbineFrame(centre,Z*s,Y,X*(-s),5.2f);
                    Blades(centre-X*s*.13f,Z*s,Y,X*(-s),4.98f,(22+j*11)*s,false);
                }
            }
            Roof();
            Bake("Nereida | trusses "+n,true);
            Mist();
            Bake("Nereida | spray "+n,false,true);
        }

        // All walkable plates and the water itself are flush with the ground.
        // Small offsets separate paint from metal without changing the route.
        void Tile(float x,float z,float w,float d,float height,Color32 paint)
        {
            Vector3 a=P(x-w*.5f,height,z-d*.5f),b=a+X*w;
            Face(a,b,b+Z*d,a+Z*d,paint);
        }
        void Strip(float a,float b,float x,float width,float height,Color32 paint)
        {
            Vector3 p=P(CX(a)+x-width/2,height,a),q=P(CX(b)+x-width/2,height,b);
            Face(p,p+X*width,q+X*width,q,paint);
        }
        void Deck()
        {
            for(float z=z0;z<z1;z+=2)
            {
                float a=W(z)+.15f,b=W(z+2)+.15f;
                Face(P(CX(z)-a,0,z),P(CX(z)+a,0,z),
                     P(CX(z+2)+b,0,z+2),P(CX(z+2)-b,0,z+2),zone==7?alloy:sea);
                if(zone!=7)
                {
                    int i=tex.Count;
                    tex[i-4]=new(-a,a);tex[i-3]=new(a,a);tex[i-2]=new(b,b);tex[i-1]=new(-b,b);
                }
                if(zone<9 && z>=10)
                {
                    foreach(int s in sides)
                    {
                        Strip(z,z+2,9.5f*s,3.82f,.009f,steel);
                        Strip(z,z+2,9.5f*s,3.53f,.012f,alloy);
                        Strip(z,z+2,7.82f*s,.12f,.018f,gold);
                        Strip(z,z+2,11.05f*s,.082f,.018f,pearl);
                        Strip(z,z+2,9.87f*s,.52f,.018f,ink);
                        Strip(z,z+.21f,9.5f*s,3.33f,.021f,steel);
                        Strip(z+.44f,z+.94f,7.82f*s,.135f,.021f,ice);
                        for(int i=1;i<=5;i++)
                            Strip(z+.33f*i,z+.33f*i+.127f,9.87f*s,.52f,.022f,steel);
                    }
                }
                if(zone==7)
                {
                    Strip(z,z+2,0,15,.011f,steel);
                    Strip(z,z+2,0,6,.014f,alloy);
                    for(int s=-1;s<=1;s+=2)
                    {
                        Strip(z,z+2,s*3.1f,.12f,.02f,amber);
                        Strip(z,z+2,s*6.86f,.69f,.02f,stripe);
                    }
                }
            }
            if(zone==0)
            {
                Tile(CX(0),-5,33,30,.009f,steel);
                for(int j=-3;j<=3;j++)Tile(j*4.5f,-5,4.41f,30,.011f,alloy);
            }
            if(zone==9)
            {
                Tile(0,508,44,36,.009f,steel);
                for(int j=-4;j<=4;j++)Tile(j*4.65f,508,4.5f,36,.011f,alloy);
            }
            if(zone!=0 && zone!=9)
            {
                float x=CX(z0);
                Tile(x,z0,W(z0)*2,4,.026f,steel);
                Tile(x,z0,W(z0)*2,3.7f,.028f,alloy);
                for(int k=-5;k<=5;k++)
                {
                    Tile(x+k*2.7f,z0,.059f,3.7f,.032f,ink);
                    Tile(x+k*2.7f,z0+1.86f,1.9f,.165f,.034f,ice);
                }
            }
            for(int z=zone*50+5;z<zone*50+49;z+=10)
            {
                if((zone==9 && z>490) || zone==4)continue;
                for(int s=-1;s<=1;s+=2)
                {
                    float x=zone==9?0:CX(z);
                    for(int j=0;j<2;j++)
                    {
                        Vector3 a=P(x+s*1.14f,.041f,z+j*.56f), b=P(x,.041f,z+j*.56f+.6f);
                        Face(a,b,b+Z*.145f,a+Z*.145f,signal);
                    }
                }
            }
        }
        static readonly int[] sides={-1,1};
        void Dock(float z)
        {
            var c=P(CX(z),.016f,z);
            Hoop(c,X,Z,8.6f,8.6f,steel,48);
            Hoop(c+Y*.003f,X,Z,8.1f,.29f,stripe,64);
            Hoop(c+Y*.005f,X,Z,6.76f,.094f,ice,64,4);
            Hoop(c+Y*.007f,X,Z,6.19f,.43f,ink,64,8);
            for(int j=0;j<16;j++)
            {
                float a=j*PI/8;
                var d=X*Sin(a)+Z*Cos(a);
                var t=X*Cos(a)-Z*Sin(a);
                var p=c+d*8.74f;
                Bar(p+Y*.046f,d*.26f,Y*.085f,t*.63f,ink);
                Bar(p+Y*.15f,d*.18f,Y*.03f,t*.46f,j%4==0?amber:white);
            }
        }
        void Island(float x,float z)
        {
            var c=P(x,.009f,z);
            Hoop(c,X,Z,5,5,steel,40);
            Hoop(c+Y*.003f,X,Z,4.86f,4.86f,alloy,40);
            Hoop(c+Y*.007f,X,Z,4.77f,.22f,gold,48);
            Hoop(c+Y*.012f,X,Z,4.42f,.114f,ice,48,3);
            Hoop(c+Y*.015f,X,Z,2.1f,.45f,steel,32,8);
        }
        void RotorFloor(float z,float r)
        {
            var p=P(0,.007f,z);
            Hoop(p,X,Z,r,.21f,ink,64);
            Hoop(p+Y*.003f,X,Z,r-.25f,.065f,ice,64,4);
            Hoop(p+Y*.004f,X,Z,r-.51f,.35f,steel,64,2);
            Hoop(p+Y*.005f,X,Z,r*.33f,.3f,ice,64,4);
        }

        void Cliffs()
        {
            for(int s=-1;s<=1;s+=2)
            {
                for(float z=z0;z<z1;z+=5)
                {
                    float baseX=Bank(s,z,zone==7?31:14);
                    float high=zone==7?R(-7,13):R(26,42);
                    float start=zone==7?-62:-4;
                    var centre=P(baseX,start,z);
                    float r=zone==7?11:R(5,9);
                    var lower=new Vector3[9];
                    var upper=new Vector3[9];
                    for(int step=0;step<7;step++)
                    {
                        var ring=P(s*R(-1,1),step*(high-start)/6,R(-.8f,.8f))+centre;
                        for(int i=0;i<8;i++)
                        {
                            float a=i*PI/4;
                            upper[i]=ring+P(Cos(a),0,Sin(a))*R(.72f,1.05f)*r+Y*R(-.88f,.88f);
                        }
                        upper[8]=upper[0];
                        if(step>0)for(int i=0;i<8;i++)
                            Face(lower[i],lower[i+1],upper[i+1],upper[i],step>=5?sandstone:basalt);
                        if(step==6)for(int i=0;i<8;i++)Face(upper[i],upper[i+1],ring,ring,sandstone);
                        var swap=upper;upper=lower;lower=swap;
                    }
                    if(zone!=7)
                    {
                        float h=R(18,34);
                        var p=P(baseX+s*4,h,z);
                        Beam(p,p+P(-s*R(4,13),R(-3,4),2),R(3.2f,6.1f),basalt);
                    }
                }
            }
        }
        void Embankment(int s)
        {
            bool open=zone==7;
            float h=open?.25f:zone==2?7.6f:zone==6?13:zone==8?16:zone==0?1.18f:4.7f;
            for(float z=z0;z<z1;z+=2)
            {
                Vector3 a=At(s,0,z),b=At(s,0,z+2);
                var edge=(a+b)*.5f;
                var longAxis=(b-a)*.5f;
                Bar(edge+Y*(h*.5f-.09f)+X*(s*.28f),X*.28f,Y*(h*.5f+.09f),longAxis,steel);
                Bar(edge+Y*h+X*(s*(open?.2f:5.2f)),X*(open?.2f:5.2f),Y*.11f,longAxis,alloy);
                Bar(edge+Y*.24f, X*.056f,Y*.05f,longAxis,(z%6==0)?ice:gold);
                if(open)
                {
                    Box(a+Y*.62f,.16f,1.32f,.16f,ink);
                    Bar(edge+Y*1.17f,X*.08f,Y*.07f,longAxis,gold);
                    Bar(edge+Y*.68f,X*.05f,Y*.05f,longAxis,steel);
                    Bar(edge-Y*3,X*.28f,Y*3,longAxis,steel);
                    Box(a+Y*1.34f,.23f,.18f,.23f,ice);
                }
                else if(z%6==0)
                {
                    Box(a-X*s*.095f+Y*h*.5f,.19f,h,.41f,ink);
                    Box(a-X*s*.21f+Y*Min(h*.61f,2),.07f,.53f,.19f,white);
                }
            }
            if(!open)
            {
                for(int k=0;k<2;k++)
                {
                    float y=Min(h-.05f,2.9f+k*.68f);
                    if(k==1&&h<2)continue;
                    float r=k==0?.23f:.13f;
                    for(float z=z0;z<z1;z+=6)
                    {
                        var a=At(s,y,z,-.11f);var b=At(s,y,Min(z1,z+6),-.11f);
                        Pipe(a,b,r,k==0?paint:alloy,7);
                        Pipe(a-(b-a)*.014f,a+(b-a)*.04f,r*1.28f,steel,7);
                    }
                }
            }
        }
        void Falls(int side,float z,float width,float height)
        {
            float x=Bank(side,z,4);
            var head=P(x,height,z);
            Pipe(head-Z*width*.58f,head+Z*width*.58f,1.16f,steel,12,true);
            // Sloped, scalloped spillway. Frontmost stream touches the river
            // against the inner wall while the high edge falls from its header.
            for(int j=0;j<7;j++)
            {
                float a=z+width*(j/7f-.5f),b=a+width/6.4f;
                Vector3 topA=P(x-side*1.06f,height,a);
                Vector3 topB=P(x-side*1.06f,height,b);
                float lead=R(-.53f,-.21f);
                Face(At(side,-.24f,a,lead),At(side,-.24f,b,lead),topB,topA,cascade,true);
            }
            for(int i=-1;i<=1;i+=2)
            {
                float zc=z+width*i*.59f;
                var p=P(x,height*.5f,zc);
                Box(p,2.2f,height+2,1.53f,alloy);
                Box(p-X*side*1.14f,.15f,height*.91f,.22f,ice);
            }
        }
        void Reservoir(int s,float z,float h)
        {
            var c=At(s,0,z,5.63f);
            Pipe(c,c+Y*h,3.8f,pearl,14,true);
            for(int k=0;k<4;k++)
            {
                var a=c+Y*(h*.28f*k);
                Pipe(a,a+Y*.36f,3.88f,k==3?paint:steel,14);
                Pipe(a+Y*.34f,a+Y*.42f,3.95f,k==3?amber:ice,14);
            }
            Pipe(c+Y*h,c+Y*(h+1.6f),1.7f,ink,10,true);
            Pipe(c+Y*(h+1),c+Y*(h+3.3f),1.47f,steel,10);
            Pipe(c+Y*(h+3.3f),c+Y*(h+3.3f)-X*s*4.8f,.94f,paint);
            var p=c-X*s*4.24f;
            Pipe(p,p+Y*(h+3.3f),.65f,paint,9);
            Box(p+Y*1.26f,1.71f,2.52f,1.94f,ink);
            Box(p+Y*1.28f-X*s*.87f,.1f,.96f,.53f,amber);
        }
        void Dormitories(int s)
        {
            for(int j=0;j<7;j++)
            {
                float z=104+j*7;
                float x=Bank(s,z,4);
                for(int floor=0;floor<3;floor++)
                {
                    float y=6.9f+floor*3.94f;
                    Box(P(x,y,z),4,3.82f,6.93f,floor==1?alloy:pearl);
                    var p=P(x-2.02f*s,y+.51f,z);
                    Box(p,.11f,1.46f,5.23f,ink);
                    for(int k=-1;k<=1;k++)
                        Box(p+Z*k*1.62f-X*s*.092f,.12f,1.23f,1.5f,R(0,1)>.72f?amber:glass);
                    Box(p-Y*1.63f,.44f,.13f,6.65f,paint);
                }
                var e=At(s,1.57f,z,-.3f);
                Box(e,.49f,2.89f,2.15f,ink);
                Box(e-X*s*.25f,.14f,2.73f,1.89f,alloy);
                Box(e-X*s*.36f+Y*1.46f,.1f,.088f,1.83f,j%3==0?amber:ice);
                Box(e-X*s*.353f+Y*.36f,.1f,.47f,1.06f,glass);
            }
        }
        void Settler(int s,float z)
        {
            var p=At(s,0,z,11.3f);
            Pipe(p,p+Y*6,7.88f,steel,24,true);
            Pipe(p+Y*5.35f,p+Y*6.19f,8.05f,stripe,24);
            Pipe(p+Y*6,p+Y*6.31f,7.68f,ice,24);
            Pipe(p+Y*6,p+Y*10,1.26f,alloy,10,true);
            for(int j=0;j<6;j++)
            {
                float a=PI*j/3;
                var t=X*Sin(a)+Z*Cos(a);
                Beam(p+Y*8,p+t*8+Y*6.2f,.34f,pearl);
                Pipe(p+t*7.9f,p+t*7.9f+Y*7,.38f,paint,7);
            }
        }
        void Ram(int s,float z)
        {
            var a=At(s,0,z,3.8f);
            Box(a+Y*9,6.1f,18,5,steel);
            for(int k=-1;k<=1;k+=2)
            {
                var p=a+Z*k*2-X*s*2.86f;
                Pipe(p,p+Y*16,.66f,alloy,9,true);
                Pipe(p+Y*5,p+Y*12,.79f,paint,9);
                for(int i=0;i<4;i++)Pipe(p+Y*(6+i),p+Y*(6.33f+i),.84f,ink,9);
            }
            Box(a+Y*12-X*s*2.5f,2.2f,2,6.8f,stripe);
            Box(a+Y*12-X*s*3.65f,.14f,.27f,6.5f,amber);
        }
        void Wreck()
        {
            for(int j=0;j<10;j++)
            {
                float z=254+j*4.55f;
                Vector3 middle=At(-1,4.1f,z,9.3f);
                float angle=-.68f+j*.124f;
                Hoop(middle,X,Y,7.54f,.68f,alloy,15,4);
                for(int k=-1;k<=1;k+=2)
                    Beam(middle+X*6.5f*k-Y*4.1f,middle+X*k*5+Y*3,.5f,paint);
                for(int k=0;k<7;k++)
                {
                    if(R(0,1)<.27f)continue;
                    float a=angle+k*PI*2/7;
                    var radial=X*Cos(a)+Y*Sin(a);
                    var t=Y*Cos(a)-X*Sin(a);
                    Bar(middle+radial*7.5f,t*2.69f,radial*.27f,Z*2.28f,k==4?paint:pearl);
                }
                if(j%3==0)
                    Beam(middle+X*6.4f,middle+X*8.6f+Y*2.4f,.34f,steel);
            }
        }
        void Salvage(float z)
        {
            var origin=At(1,0,z,4.38f);
            for(int k=0;k<15;k++)
            {
                float a=R(-.64f,.64f);
                Bar(origin+P(R(0,4),R(3,6),R(-8,8)),
                    P(Cos(a),Sin(a),0)*2.5f,P(-Sin(a),Cos(a),0)*1.6f,Z*1.8f,k%3==0?paint:steel);
            }
        }
        void Dam(int s)
        {
            for(int j=0;j<7;j++)
            {
                float z=352+j*7;
                var a=At(s,-36,z,17+R(0,3));
                Pipe(a,a+Y*R(16,25),4.15f,alloy,12,true);
                Beam(a+Y*17,At(s,-2,z),1.65f,steel);
                Pipe(a,a+Y*34,1.51f,paint,9,true);
                Pipe(a+Y*33,a+Y*33.44f,1.66f,amber,9);
            }
            var deck=At(s,-10,378,18);
            Pipe(deck-Y*1.6f,deck,9,steel,24,true);
            Hoop(deck+Y*.06f,X,Z,8,.35f,ice,32,4);
            Hoop(deck+Y*.1f,X,Z,6,.45f,stripe,32);
            Box(deck+Y*.43f,6,.82f,4,pearl);
            Box(deck+Y*.79f,2,1.58f,7,alloy);
            Box(deck+Y*1.33f,1.82f,.81f,2,glass);
        }
        void Network(int s)
        {
            for(int j=0;j<5;j++)
            {
                float z=405+j*10;
                var p=At(s,2.15f,z,-.14f);
                Box(p,.46f,3.68f,7.89f,ink);
                Box(p-X*s*.24f,.1f,3.25f,7.44f,glass);
                var last=p-X*s*.34f-Z*3;
                for(int k=0;k<12;k++)
                {
                    var q=p-X*s*.34f+P(0,R(-1.22f,1.22f),k*.54f-3);
                    Beam(last,q,.043f,ice);
                    Box(q,.11f,.175f,.175f,k%4==0?amber:signal);
                    last=q;
                }
                Box(p+Y*7.54f+X*s*3,2.95f,14,1.65f,ink);
                Box(p+Y*7.54f+X*s*1.39f,.66f,13,.83f,amber);
            }
        }

        void EndCap(float z)
        {
            Box(P(0,7,z),68,18,3,steel);
            for(int j=-4;j<=4;j++)
            {
                var a=P(j*6,0,z);
                float y=R(18,34);
                Box(a+Y*y*.5f,5.46f,y,7,basalt);
                Pipe(a,a+Y*9,3.8f,alloy,9,true);
            }
            Bake("Nereida | terminal cliff");
        }
        void TurbineFrame(Vector3 c,Vector3 u,Vector3 v,Vector3 axis,float r)
        {
            Pipe(c-axis*2.7f,c-axis*.34f,r,steel,28,true);
            Hoop(c-axis*.32f,u,v,r*.96f,r*.96f,ink);
            Hoop(c,u,v,r*1.07f,r*.113f,alloy);
            Hoop(c+axis*.02f,u,v,r*1.06f,r*.055f,stripe,64,4);
            Hoop(c+axis*.03f,u,v,r*.94f,r*.05f,ice,64,8);
            for(int i=0;i<8;i++)
            {
                float a=i*PI/4;
                var d=u*Sin(a)+v*Cos(a);
                var edge=u*Cos(a)-v*Sin(a);
                Bar(c+d*r*1.065f,d*r*.086f,edge*r*.089f,axis*.26f,steel);
                Bar(c+d*r*1.065f+axis*.27f,d*r*.056f,edge*r*.064f,axis*.06f,amber);
            }
            Bake("Nereida | wheel pit",zone!=6);
        }
        void Blades(Vector3 pivot,Vector3 u,Vector3 v,Vector3 axis,float r,float speed,bool overhead)
        {
            for(int i=0;i<12;i++)
            {
                float a=i*PI/6;
                var d=u*Sin(a)+v*Cos(a);
                var t=u*Cos(a)-v*Sin(a);
                var p=d*r;
                var q=t*r;
                Face(p*.115f,p*.21f+q*.14f,p*.935f+q*.15f+axis*.14f,p*.94f-q*.20f,i%3==0?paint:alloy);
                Face(p*.21f+q*.14f,p*.24f+q*.18f-axis*.18f,p*.92f+q*.18f-axis*.32f,p*.935f+q*.15f+axis*.14f,steel);
                Face(p*.83f-q*.14f+axis*.15f,p*.83f+q*.15f+axis*.15f,p*.86f+q*.15f+axis*.15f,p*.86f-q*.14f+axis*.15f,pearl);
            }
            Pipe(Vector3.zero,axis*.49f,r*.246f,steel,16,true);
            Hoop(axis*.51f,u,v,r*.205f,r*.05f,ice,32,8);
            Pipe(axis*.49f,axis*.76f,r*.145f,paint,12,true);
            Bake("Nereida | rotor",overhead,false,pivot,axis,speed);
        }
        static readonly int[] segments={63,6,91,79,102,109,125,7,127,111};
        void Digit(Vector3 c,int index,Color32 lamp)
        {
            for(int k=0;k<7;k++)
            {
                if((segments[index]&(1<<k))==0)continue;
                bool h=k==0||k==3||k==6;
                float x=h?0:k<3?.405f:-.405f;
                float y=k==0?.79f:k==3?-.79f:k==6?0:k==1||k==5?.395f:-.395f;
                Box(c+P(x,y,0),h?.79f:.14f,h?.14f:.68f,.05f,lamp);
            }
        }
        void Roof()
        {
            float baseZ=zone*50+1;
            if(zone==0)baseZ=29;
            float x=CX(baseZ),w=W(baseZ);
            Vector3 p=P(x,7.88f,baseZ);
            var col=zone==4 || zone==9 ? amber:ice;
            Box(p,w*2+9,1.58f,2.1f,steel);
            Box(p-Y*.72f-Z*1.09f,w*2+4,.19f,.17f,alloy);
            Pipe(p-X*(w+4)+Y*1.3f,p+X*(w+4)+Y*1.3f,.62f,paint,12);
            for(int s=-1;s<=1;s+=2)
            {
                var edge=p+X*(w+1)*s;
                Box(edge-Y*3,2,11,3.27f,alloy);
                Beam(edge-Y*3.47f,edge-X*s*4.55f,.89f,steel);
                Box(edge-Y*2.84f-Z*1.68f,.39f,5.21f,.1f,col);
                for(int k=0;k<6;k++)
                {
                    float d=(k+.5f)*w/6;
                    Box(p+X*d*s-Z*1.14f,w*.133f,.53f,.21f,ink);
                    Box(p+X*d*s-Z*1.27f,w*.104f,.105f,.09f,col);
                    Pipe(p+X*d*s+Y*1.29f,p+X*(d+.31f)*s+Y*1.29f,.71f,alloy);
                }
            }
            Box(p-Z*1.31f,4.83f,2.72f,.24f,ink);
            Box(p-Z*1.46f-Y*1.22f,4.35f,.09f,.07f,col);
            Digit(p-Z*1.46f-X*.62f,(zone+1)/10,white);
            Digit(p-Z*1.46f+X*.62f,(zone+1)%10,white);
            if(zone==7 || zone==9 || zone==0)return;
            for(int j=0;j<5;j++)
            {
                float z=zone*50+5+j*10;
                float h=zone==4?22:14;
                var ridge=P(CX(z),h,z);
                for(int s=-1;s<=1;s+=2)
                {
                    var elbow=At(s,h*.61f,z,1.72f);
                    Beam(elbow,ridge+X*s*W(z)*.38f,1.23f,zone==5?basalt:alloy);
                    Beam(elbow-Z*.59f,ridge+X*s*W(z)*.38f-Z*.59f,.24f,paint);
                    if(zone==4)
                    {
                        Beam(P(0,19,225),elbow,1.03f,alloy);
                        continue;
                    }
                    var axis=ridge+X*s*6.28f;
                    Pipe(axis-Z*5.2f,axis+Z*5.2f,.47f,steel);
                    Pipe(axis-Z*5.2f-Y*.67f,axis+Z*5.2f-Y*.67f,.18f,amber,7);
                    Box(ridge+X*s*11.7f+Y*.64f,15.2f,.44f,10.06f,ink);
                    if(zone==3 || zone==6)Beam(ridge+X*s*1.1f,axis-Y*1.53f,.42f,alloy);
                }
                Beam(ridge-X*7,ridge+X*7,.85f,steel);
            }
        }
        void Mist()
        {
            for(int j=0;j<3;j++)
            {
                float z=zone*50+9+j*16;
                if(zone==9 && z>490)continue;
                float x=CX(z)+R(-7,8);
                float high=zone==0?31:17;
                float spread=zone==0?8:5.4f;
                Face(P(x-spread,0,z),P(x+spread,0,z),
                     P(x-2,high,z+4),P(x-9,high,z+4),C(174,217,201,23),true);
                Face(P(x+3,0,z-.2f),P(x+6,0,z-.2f),
                     P(x-4,high,z+3.8f),P(x-5,high,z+3.8f),C(125,149,141,23),true);
            }
            for(int s=-1;s<=1;s+=2)
            {
                if(zone==0||zone==9||zone==5||zone==4)
                {
                    float z=zone==0?(s<0?22:34):zone==5?267:zone==4?225:456;
                    var p=At(s,.08f,z,-1);
                    Face(p-Z*8,p+Z*8,p+Z*7+Y*5,p-Z*9+Y*5,C(106,226,228,84),true);
                    Face(p-X*7-Z*4,p+X*7+Z*4,p+X*7+Z*4+Y*4,p-X*7-Z*4+Y*4,C(90,156,189,84),true);
                    if(zone==0 && s<0)
                        Face(p-X*2,p+X*17,p+X*17+Y*9,p-X*2+Y*9,C(244,239,222,155),true);
                }
                for(int j=0;j<8;j++)
                {
                    float z=zone*50+3+j*6;
                    var p=At(s,zone==7?1.34f:.42f,z,-.11f);
                    Face(p-Z*.74f-Y*.63f,p+Z*.74f-Y*.63f,p+Z*.74f+Y*.63f,p-Z*.74f+Y*.63f,C(12,65,66,220),true);
                }
            }
            for(int i=0;i<74;i++)
            {
                float z=R(z0,z1);
                var p=P(CX(z)+R(-13,13),R(.25f,8),z);
                var u=(X+Z*R(-1,1))*R(.025f,.061f);
                var v=Y*R(.036f,.105f);
                Face(p-u-v,p+u-v,p+u+v,p-u+v,C(168,196,165,255),true);
            }
        }
    }
}
}
