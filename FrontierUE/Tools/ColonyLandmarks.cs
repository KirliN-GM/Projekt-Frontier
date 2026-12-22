using System;
using System.Linq;
using UnityEngine;
using Frontier.Campaign;

// Additional UE wayfinding in the same authored mesh space. These are decals
// and props. Only the coloured moving beacon in the game owns interaction.
static partial class ColonyBake
{
    static void Landmarks()
    {
        var m=new ColonyMesh();
        Color32 dark=new(27,39,48,255),rim=new(149,166,169,255),lamp=new(47,236,205,31),orange=new(247,139,51,32);
        var accent=MissionTravel.Accent(Map);
        if(Map>=4)foreach(var job in mains)
        {
            m.Frame(job.At,job.At.x>0?19:-19);
            var p=Vector3.zero;
            var up=Vector3.up;
            m.Drum(p,.6f,.46f,.095f,dark,8);
            m.Drum(up*.095f,.46f,.42f,.071f,rim,8);
            m.Box(up*.58f,new(.63f,.83f,.37f),dark);
            for(int s=-1;s<=1;s+=2)
            {
                m.Box(new(.31f*s,.68f,0),new(.062f,1.04f,.4f),accent);
                m.Box(new(.309f*s,.56f,-.21f),new(.041f,.63f,.027f),lamp);
            }
            if(job.Seconds>2)
            {
                m.Drum(up*1.05f,.52f,.54f,.20f,rim);
                m.Drum(up*1.25f,.37f,.37f,.55f,orange);
                for(int i=0;i<6;i++)
                {
                    var q=ColonyMesh.Arc(i*60,.39f,1.25f);
                    m.Pipe(q,q+up*.59f,.045f,dark);
                }
                m.Drum(up*1.8f,.55f,.39f,.21f,dark);
            }
            else
            {
                m.Box(up*1.31f,new(1.09f,.72f,.24f),rim);
                m.Box(up*1.31f,new(.98f,.64f,.30f),dark);
                for(int k=0;k<5;k++)m.Box(new(-.05f*k,1.51f-.09f*k,-.16f),new(.76f-.1f*k,.035f,.023f),k==0?lamp:accent);
                m.Box(new(0,.98f,-.29f),new(.93f,.094f,.39f),dark,Quaternion.Euler(-16,0,0));
            }
        }
        foreach(var p in optional.Distinct())
        {
            m.Frame(p);
            for(int s=0;s<4;s++)m.Stripe(Vector3.up*.053f,.93f,1.02f,orange,s*90+6,s*90+62,9);
        }
        m.Frame(Point(Map==2?251:ColonyPath.Final+61));
        for(int s=0;s<8;s++)
        {
            m.Stripe(Vector3.up*.082f,2.52f,2.83f,dark,s*45+2,s*45+41,9);
            m.Stripe(Vector3.up*.085f,2.61f,2.73f,lamp,s*45+5,s*45+38,9);
            var p=ColonyMesh.Arc(45*s,2.68f);
            m.Drum(p,.15f,.12f,.29f,dark,8);
            m.Drum(p+Vector3.up*.29f,.119f,.119f,.075f,lamp,8);
        }
        if(Map==2)
        {
            m.Frame(Vector3.zero);
            for(int z=6;z<205;++z)foreach(var s in new[]{-1,1})
            {
                if(z%5==1)continue;
                Vector3 A(float w,int d)=>Point(z+d,s*1.2f+w+.84f*MathF.Sin((z+d)*.111f))+Vector3.up*.023f;
                m.Quad(A(-.14f,0),A(-.14f,1),A(.14f,1),A(.14f,0),new(148,95,59,255));
            }
        }
        DeckPaint(m);
        var root=new GameObject("Local wayfinding");
        root.transform.position=Vector3.forward*DuneWorld.Origin;
        m.Bake(root.transform,"Route markers",new Material(Resources.Load<Shader>("ColonyWorks")));
    }

    static void DeckPaint(ColonyMesh m)
    {
        m.Frame(Vector3.zero);
        void Line(float x0,float z0,float x1,float z1,float y,float width,Color32 tint)
        {
            Vector3 a=new(x0,y,z0),b=new(x1,y,z1);
            var band=Vector3.Cross(Vector3.up,b-a).normalized*width*.5f;
            m.Quad(a-band,b-band,b+band,a+band,tint);
        }
        if(Map==5)
        {
            // Stagger the short joints as in EdenSurface's rain paver shader.
            Color32 seam=new(73,91,74,255);
            for(int j=-10;j<200;j++)
            {
                float a=j/.628f,b=(j+1)/.628f;
                Line(-16,a,16,a,.002f,.031f,seam);
                for(int i=-7;i<=7;i++)
                {
                    float x=(i+.5f*(j&1))/.45f;
                    Line(x,a+.015f,x,b-.015f,.002f,.027f,seam);
                }
            }
        }
        if(Map==12||Map==13)
        {
            bool ward=Map==12;
            Color32 seam=ward?new(49,62,81,255):new(51,56,60,255);
            Color32 trim=ward?new(115,133,145,255):new(101,107,99,255);
            float y=ward?.016f:.004f;
            float step=ward?2.5f:50f/13;
            for(int i=-5;i<ColonyPath.End/step;i++)
            {
                float z=i*step;
                Line(-19,z,19,z,y,.044f,seam);
                float dx=ward?2.2f:3.85f;
                for(int j=-4;j<=4;j++)
                {
                    float x=dx*j;
                    Line(x,z+.022f,x,z+step-.022f,y,.031f,seam);
                    Line(x+.08f,z+.086f,x+.31f,z+.086f,y,.042f,trim);
                    Line(x-.08f,z+step-.086f,x-.31f,z+step-.086f,y,.042f,trim);
                }
            }
        }
        if(Map==14)
        {
            Color32 taxi=new(215,182,89,255);
            for(int n=1;n<=12;n++)
            for(int i=1;i<50;i+=4)
            {
                if(i>18&&i<32)continue;
                float z=(n-1)*50+i;
                Line(ColonyWorks.NeonAvenue(n,i),z,ColonyWorks.NeonAvenue(n,i+1),z+1,.028f,.117f,taxi);
            }
        }
        if(Map>=12)for(int n=1;n<=12;n++)
        {
            if(!GantryGuard.HasBridge(Map,n))continue;
            Color32 marker=Map==15?new(38,97,145,255):new(214,198,154,255);
            foreach(int s in new[]{-1,1})
            {
                float z=(n-1)*50+25+s*19.77f;
                for(int k=0;k<2;k++)
                {
                    float tip=z+s*.68f*k;
                    Line(-.84f,tip+s*.42f,0,tip,.052f,.13f,marker);
                    Line(.84f,tip+s*.42f,0,tip,.052f,.13f,marker);
                }
            }
        }
    }
}
