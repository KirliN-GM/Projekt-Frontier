namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class ColonyWorks
{
    // One bay in each quadrant leaves an uninterrupted cross between all four doors.
    // Furniture, lettering and indicator LEDs are baked into the room's own mesh.
    void FurnishWard(Vector3 center,int kind,int seed)
    {
        var fit=new WardKit(this);
        for(int i=0;i<4;i++)fit.Install(center,kind,i,seed);
    }

    sealed class WardKit
    {
        readonly ColonyWorks site;
        Vector3 origin;
        int sx,sz,variant;
        Color32 light,paint;
        static readonly Color32
            Alloy=new(121,132,147,255), Foam=new(208,219,218,255), Graphite=new(49,54,71,255),
            Rubber=new(27,30,39,255), Slate=new(70,80,96,255), Blue=new(54,118,144,255),
            Red=new(162,61,51,255), Teal=new(47,113,117,255), Oak=new(144,102,77,255),
            Copper=new(176,106,65,255), Linen=new(185,198,219,255), Screen=new(14,46,57,255),
            Ice=new(72,185,223,32), Mint=new(63,213,167,38), Warn=new(245,124,41,38),
            White=new(177,221,233,34);
        public WardKit(ColonyWorks site) => this.site=site;

        Vector3 At(float x,float y,float z)=>origin+P(sx*x,y,sz*z);
        void Box(float x,float y,float z,float w,float h,float d,Color32 color,float yaw=0)
        {
            if(yaw==0)site.Box(At(x,y,z),w,h,d,color);
            else site.SalvageBlock(At(x,y,z),w,h,d,sx*sz*yaw,color);
        }
        void Top(float x,float y,float z,float w,float d,Color32 color)
            =>site.Quad(At(x,y,z),P(0,0,d*.5f),P(w*.5f,0,0),color);
        void Front(float x,float y,float z,float w,float h,Color32 color)
            =>site.Quad(At(x,y,z),P(-sz*w*.5f,0,0),P(0,h*.5f,0),color);

        void Hull(float x,float z,float w,float h,float d)
        {
            site.Solid(At(x,h*.5f,z),P(w,h,d),"Helios | furniture");
            Top(x,.035f,z,w+.14f,d+.14f,Slate);
            Top(x,.038f,z,w+.02f,d+.02f,Graphite);
        }

        // Circular work surfaces have a metal apron and a separate inset cap.
        void Disc(float x,float y,float z,float r,float h,Color32 cap,int count=14)
        {
            Vector3 center=At(x,y,z),axis=Vector3.up*(h*.5f);
            Vector3 side=Vector3.right*r;
            void Vertex(Vector3 v){site.pos.Add(v);site.colors.Add(cap);site.normals.Add(Vector3.up);}
            int first=site.pos.Count;
            Vertex(center+axis);
            for(int i=1;i<=count;i++)
            {
                float a=i*2*PI/count;
                var next=i==count?Vector3.right*r:P(Cos(a)*r,0,Sin(a)*r);
                int start=site.pos.Count;
                Vertex(center+axis+side);Vertex(center+axis+next);
                site.indices.Add(first);site.indices.Add(start+1);site.indices.Add(start);
                site.Quad(center+(side+next)*.5f,axis,(next-side)*.5f,Alloy);
                side=next;
            }
        }

        public void Install(Vector3 center,int kind,int index,int seed)
        {
            sx=(index&1)==0?-1:1;
            sz=index<2?-1:1;
            variant=(seed+index*3)&7;
            origin=center+P(sx*3.04f,0,sz*3.46f);
            light=variant%3==0?Mint:Ice;
            paint=kind switch {0=>Linen,1=>Blue,2=>variant%2==0?Copper:Slate,
                3=>Oak,4=>Copper,5=>Teal,_=>Graphite};
            switch(kind)
            {
                case 0: Bed(false);break;
                case 1: Office();break;
                case 2: Stores();break;
                case 3: if(index==seed%4) Office(); else Meeting();break;
                case 4: Canteen();break;
                case 5: if(index%2==seed%2) Bed(true); else Lab();break;
                default: Racks();break;
            }
        }

        void Readout(float x,float y,float z,float w,bool vital)
        {
            float h=w*.59f;
            Box(x,y,z,w,h,.083f,Rubber);
            Front(x,y,z-.045f,w*.9f,h*.82f,Screen);
            Front(x,y+h*.32f,z-.049f,w*.77f,h*.055f,light);
            for(int i=0;i<10;i++)
            {
                float bar=vital?(i==4?.44f:i==5?.17f:.064f):.1f+.24f*Abs(Sin(variant+i));
                Front(x+(i-4.5f)*w*.074f,y+h*(vital?(i==5?-.14f:-.06f):bar*.5f-.25f),
                    z-.052f,w*.051f,h*bar,i==4?White:light);
            }
            Front(x+w*.38f,y-h*.45f,z-.044f,w*.086f,.021f,Warn);
        }

        void Bed(bool surgical)
        {
            const float x=-.24f;
            Hull(x,0,1.22f,1.02f,2.4f);
            Box(x,.23f,0,.7f,.36f,1.68f,Graphite);
            Box(x,.45f,0,.85f,.14f,1.87f,Alloy);
            Box(x,.6f,0,1.11f,.17f,2.25f,Slate);
            Box(x,.74f,0,1.02f,.16f,2.15f,Foam);
            Box(x,.86f,.77f,.76f,.096f,.43f,Linen);
            Box(x,.84f,-.41f,1.035f,.055f,1.28f,surgical?Teal:variant<4?Linen:Blue);
            Box(x,.877f,-.94f,1.05f,.025f,.116f,surgical?Mint:Foam);
            for(int s=-1;s<=1;s+=2)
            {
                Box(x,.79f,s*1.14f,1.19f,.43f,.12f,Alloy);
                Box(x,.98f,s*1.14f,1.2f,.09f,.134f,surgical?Teal:Copper);
                Box(x+s*.55f,.81f,.15f,.058f,.23f,1.22f,Graphite);
                Box(x+s*.55f,.94f,.15f,.072f,.056f,1.27f,Foam);
                for(int t=-1;t<=1;t+=2)
                    Box(x+s*.44f,.14f,t*.79f,.13f,.21f,.23f,Rubber);
            }
            // IV hanger, fluid bag with a calibrated strip, drip line and pump.
            const float iv=.72f;
            Box(iv,.115f,.51f,.46f,.12f,.46f,Slate);
            Box(iv,1.08f,.51f,.044f,1.96f,.044f,Alloy);
            Box(iv,2.02f,.51f,.46f,.044f,.054f,Alloy);
            Box(iv-.15f,1.81f,.51f,.15f,.355f,.105f,Foam);
            Box(iv-.15f,1.74f,.51f,.157f,.208f,.11f,light);
            Box(iv-.15f,1.23f,.51f,.016f,.82f,.016f,Foam);
            Box(iv,1.19f,.51f,.25f,.31f,.15f,Graphite);
            Front(iv,1.21f,.43f,.18f,.12f,light);
            Box(.84f,.52f,1.08f,.59f,.99f,.5f,Slate);
            Hull(.81f,.82f,.64f,1.19f,1.12f);
            Box(.84f,1.22f,1.08f,.068f,.5f,.068f,Alloy);
            Readout(.84f,1.54f,1.08f,.78f,true);
            if(!surgical)return;
            Box(.94f,1.28f,-.67f,.112f,2.46f,.112f,Alloy);
            Box(.37f,2.46f,-.67f,1.24f,.11f,.13f,Graphite);
            Box(x,2.37f,-.67f,.13f,.2f,.14f,Alloy);
            Disc(x,2.23f,-.67f,.455f,.15f,Teal);
            Disc(x,2.14f,-.67f,.409f,.043f,White);
            Top(x,2.31f,-.67f,.43f,.09f,Foam);
            Top(x,2.313f,-.67f,.09f,.43f,Foam);
        }

        void Seat(float x,float z,float yaw)
        {
            float a=yaw*Deg2Rad;
            Box(x,.095f,z,.42f,.078f,.43f,Rubber,yaw);
            Box(x,.288f,z,.092f,.345f,.092f,Alloy);
            Box(x,.48f,z,.48f,.119f,.46f,Graphite,yaw);
            Box(x,.555f,z,.454f,.066f,.43f,paint,yaw);
            x-=Sin(a)*.219f;z-=Cos(a)*.219f;
            Box(x,.75f,z,.474f,.44f,.078f,Slate,yaw);
            Box(x,.979f,z,.473f,.054f,.09f,paint,yaw);
        }

        void Office()
        {
            Hull(0,.13f,2.26f,1.06f,1.91f);
            Box(0,.87f,.62f,2.31f,.132f,.99f,Graphite);
            Box(0,.947f,.62f,2.27f,.04f,.97f,Slate);
            Box(0,.807f,.129f,1.67f,.034f,.036f,light);
            for(int s=-1;s<=1;s+=2)
            {
                Box(s*.88f,.427f,.62f,.42f,.803f,.87f,paint);
                for(int i=0;i<3;i++)
                {
                    Front(s*.88f,.2f+i*.239f,.18f,.362f,.205f,Slate);
                    Front(s*.88f,.26f+i*.239f,.174f,.17f,.035f,Alloy);
                }
                Box(.53f*s,1.1f,.88f,.16f,.31f,.08f,Alloy);
                Readout(.53f*s,1.43f,.88f,.997f,false);
            }
            Box(0,.984f,.37f,.73f,.043f,.252f,Rubber);
            for(int i=-4;i<=4;i++)Top(i*.07f,1.008f,.37f,.054f,.166f,i==0?Ice:Alloy);
            Box(.68f,.987f,.51f,.37f,.04f,.46f,Foam,14);
            Seat((variant-4)*.06f,-.45f,(variant-4)*5);
        }

        void Parcel(float x,float z,float y,int k)
        {
            var c=k%3==0?Alloy:k%3==1?Blue:paint;
            Box(x,y+.34f,z,.965f,.648f,1.12f,c);
            Box(x,y+.685f,z,1.001f,.093f,1.13f,Graphite);
            Box(x,y+.74f,z,.868f,.042f,.977f,c);
            for(int s=-1;s<=1;s+=2)
                Box(x+s*.31f,y+.386f,z,.069f,.766f,1.14f,Slate);
            Top(x,y+.766f,z,.41f,.177f,Foam);
            for(int j=0;j<5;j++)Top(x+j*.052f-.108f,y+.77f,z,.018f,.14f,Rubber);
            Front(x,y+.47f,z-.565f,.31f,.11f,Graphite);
            Front(x+.14f,y+.17f,z-.566f,.12f,.079f,Warn);
        }

        void Stores()
        {
            Hull(0,0,2.25f,.96f,2.58f);
            for(int s=-1;s<=1;s+=2)
            {
                Box(s*.81f,.113f,0,.17f,.16f,2.7f,Oak);
                Box(s*.6f,.24f,0,1.185f,.13f,2.69f,Alloy);
                Parcel(s*.585f,-.68f,.306f,variant+s+2);
                Parcel(s*.585f,.68f,.306f,variant-s+3);
            }
            if(variant%2==0)
            {
                Parcel(.585f,.68f,1.079f,1);
                Hull(.585f,.68f,1.01f,1.83f,1.15f);
            }
        }

        void Meeting()
        {
            Hull(0,0,2.26f,1.02f,2.51f);
            Box(0,.47f,0,.51f,.837f,1.98f,Slate);
            Box(0,.885f,0,1.29f,.126f,2.57f,Graphite);
            Box(0,.95f,0,1.225f,.058f,2.523f,Oak);
            Top(0,.986f,0,.39f,2.1f,Slate);
            Top(0,.99f,0,.257f,1.93f,Screen);
            for(int j=-1;j<=1;j++)
            for(int s=-1;s<=1;s+=2)
            {
                Seat(.946f*s,.826f*j,-s*90);
                Top(.413f*s,.988f,.826f*j,.235f,.372f,Graphite);
                Top(.413f*s,.992f,.826f*j,.182f,.309f,(j+s+variant)%3==0?light:Screen);
            }
            for(int j=-4;j<=4;j++)Top(0,.995f,.201f*j,.103f+.05f*Cos(j),.059f,light);
        }

        void Canteen()
        {
            Hull(0,0,2.24f,1.0f,2.25f);
            Disc(0,.114f,0,.415f,.139f,Graphite);
            Disc(0,.455f,0,.111f,.715f,Alloy,8);
            Disc(0,.836f,0,.813f,.132f,Oak,18);
            Disc(0,.91f,0,.717f,.031f,Slate,18);
            for(int j=0;j<5;j++)
            {
                float yaw=72*j+variant*6,a=yaw*Deg2Rad;
                float x=Sin(a),z=Cos(a);
                Seat(-.99f*x,-.99f*z,yaw);
                if((j+variant)%2==0)continue;
                Disc(-.501f*x,.942f,-.501f*z,.151f,.03f,Foam,10);
                Disc(-.48f*x+.179f*z,1.015f,-.48f*z-.179f*x,.063f,.18f,variant%2==1?Teal:Copper,7);
            }
            Disc(0,1.04f,0,.114f,.218f,Graphite,9);
            Disc(0,1.166f,0,.092f,.047f,White,9);
        }

        void Lab()
        {
            Hull(0,.54f,2.21f,1.1f,1.04f);
            Box(0,.538f,.54f,2.22f,1.023f,.98f,Foam);
            Box(0,1.074f,.54f,2.28f,.092f,1.08f,Teal);
            for(int i=-1;i<=1;i++)
            {
                Front(i*.69f,.588f,.041f,.624f,.801f,Alloy);
                Front(i*.69f,.889f,.035f,.32f,.048f,Graphite);
                Disc(i*.281f,1.308f,.45f,.114f,.354f,i==0?Red:Blue,8);
                Disc(i*.281f,1.546f,.45f,.103f,.14f,Foam,8);
            }
            for(int s=-1;s<=1;s+=2)
            {
                Box(s*.84f,1.4f,.723f,.08f,.547f,.095f,Alloy);
                Box(s*.863f,1.69f,.723f,.381f,.27f,.244f,Slate);
                Readout(s*.792f,1.69f,.565f,.67f,true);
            }
            Seat(0,-.56f,-5);
            Hull(0,-.56f,.5f,.98f,.54f);
        }

        void Racks()
        {
            Hull(0,.28f,2.34f,2.21f,1.4f);
            for(int s=-1;s<=1;s+=2)
            {
                float x=.595f*s;
                Box(x,1.12f,.28f,1.095f,2.19f,1.351f,Graphite);
                Box(x,2.23f,.28f,1.124f,.097f,1.372f,Alloy);
                for(int i=-3;i<=3;i++)
                {
                    Top(x,2.284f,.28f+i*.147f,.811f,.086f,Rubber);
                    float y=1.12f+.266f*i;
                    Box(x,y,-.418f,.944f,.229f,.056f,Slate);
                    for(int j=0;j<4;j++)Front(x-.109f,y-.06f+j*.04f,-.452f,.58f,.02f,Rubber);
                    Front(x+.32f,y,-.454f,.126f,.057f,(variant+i+s)%4==0?Warn:light);
                }
                Box(x,2.108f,-.423f,.972f,.065f,.036f,light);
            }
        }
    }
}
}
