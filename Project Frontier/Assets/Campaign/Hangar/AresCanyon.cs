namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

internal static partial class ColonyModel
{
    // Only the two CPU buffers are cached. Every view owns the meshes it bakes
    // and may safely destroy them, including when swapping building previews.
    static void Canyon(Transform root,Material soil)
    {
        CanyonFloor.Relief.Bake(root,"Ares / impact basin",soil);
        CanyonFloor.Cliffs.Bake(root,"Ares / sandstone escarpment",soil);
    }

    static class CanyonFloor
    {
        internal static readonly ColonyMesh Relief=new(15100), Cliffs=new(27000);
        const float InvSqrtTwo=.70710678f;
        const int Sectors=224,Rows=65;
        const float Bed=-.16f;
        static readonly Color32
            Dust=new(219,134,74,255), Rust=new(154,69,39,255),
            Bronze=new(176,69,34,255), Ochre=new(246,140,69,255), Shale=new(125,54,38,255);
        static readonly System.Random random=new(463709);
        static float Range(float a,float b)=>a+(b-a)*(float)random.NextDouble();

        // u is the axis across the southern gate, v follows the central avenue.
        static Vector3 Basin(float u,float v)=>P((v+u)*InvSqrtTwo,0,(v-u)*InvSqrtTwo);
        static float Side(Vector3 p)=>(p.x-p.z)*InvSqrtTwo;
        static float Depth(Vector3 p)=>(p.x+p.z)*InvSqrtTwo;
        static float Pad(Vector3 p)=>Max(Max(Abs(p.x),Abs(p.z)),(Abs(p.x)+Abs(p.z))*InvSqrtTwo);

        readonly struct Impact
        {
            internal readonly Vector3 centre;
            internal readonly float radius;
            internal Impact(float u,float v,float size){centre=Basin(u,v);radius=size;}
        }
        static readonly Impact[] pits={
            new(-36,14,5.6f),new(-41,9,2.4f),new(-27,-27,4.0f),
            new(-18,-31.6f,3.8f),new(-6,37,5.7f),new(1.7f,35,2.7f),
            new(36.8f,-3.3f,5.3f),new(34.5f,4.4f,2.5f),new(24,-29.3f,5.1f),
            new(31,-26.6f,2.6f),new(46,23,6.7f),new(-15,-53,7.7f),
            new(-55,-27,7.9f),new(-35,52,9.3f),new(42,-51,12),new(16,54,8.2f)
        };

        // Small formations frame the foreground. The high ridges are behind
        // them, leaving both the aircraft approach and the wall drill visible.
        readonly struct Formation
        {
            internal readonly Vector3 centre;
            internal readonly float width,length,height;
            internal Formation(float u,float v,float w,float d,float h)
            {
                var position=Basin(u,v);
                // Bias only the steepest groups a little farther away. This
                // keeps their ledges tall without hiding the sentry towers.
                float pad=Pad(position);
                float setback=Clamp(29.5f+h*1.28f+.47f*Min(w,d)-pad,0,2.4f);
                centre=position*((pad+setback)/pad);
                width=w;length=d;height=h;
            }
        }
        static readonly Formation[] landmarks={
            new(-33,-16,2.4f,4.6f,4.7f),new(-39,-11,5.1f,6.9f,8.5f),
            new(-44,-3,5.8f,7,10.5f),new(-39,3,3.9f,5,7.2f),
            new(-49,15,4,8,11),new(-30,24,4.6f,3.2f,6.9f),
            new(-23,33,5,4,8),new(-16,39,4,4,10.3f),
            new(10,39,5.9f,4,9),new(17,35,5,3.2f,7),
            new(26,27,3,4,6),new(31,24,3,3,5),
            new(37,13,4,6,6.9f),new(43,9,4.7f,6,10.5f),
            new(48,2,4.4f,5.8f,9.1f),new(37,-14,5.3f,3.9f,7.4f),
            new(32,-21,3.8f,3.5f,5.4f),new(16,-36,3.7f,4.3f,3.3f),
            new(-12,-38,3.4f,4,4.2f),new(-26,-35,5,3,3.6f),
            new(-10,-47,4,7,6.3f),new(9,-49,3.6f,6,7.4f)
        };

        static CanyonFloor()
        {
            Regolith();
            var ridges=new CragBuilder();
            foreach(var cliff in landmarks)ridges.Outcrop(cliff,true);
            for(int i=0;i<27;i++)
            {
                float a=(i+.28f)*360/27;
                var p=Arc(a,Range(60,79));
                if(Depth(p)<0 && Abs(Side(p))<17)continue;
                ridges.Outcrop(new Formation(Side(p),Depth(p),Range(6,11),Range(6,10),Range(12,21)),false);
            }
            Scatter();
        }

        static float Height(Vector3 p,out float weather)
        {
            float radius=Pad(p),u=Side(p),v=Depth(p);
            float road=v<0 ? SmoothStep(0,1,InverseLerp(4.6f,8,Abs(u))):1;
            float exposure=road*SmoothStep(0,1,InverseLerp(31.7f,36,radius));
            float low=PerlinNoise(31+p.x*.082f,115+p.z*.082f);
            float fine=PerlinNoise(161+p.x*.382f,19+p.z*.382f);
            float elevation=(low-.28f)*1.03f+.36f*(fine-.5f);
            weather=.63f*low+.37f*fine+.21f*(1-road);
            if(radius>48)
                elevation+=SmoothStep(0,7,InverseLerp(48,99,radius))*PerlinNoise(125+p.x*.032f,38+p.z*.032f);
            foreach(var pit in pits)
            {
                float d=(p-pit.centre).sqrMagnitude;
                float r=pit.radius;
                if(d>2.25f*r*r)continue;
                float t=Sqrt(d)/r+.16f*(fine-.5f);
                float bowl=Clamp01(1-t*t);
                float crest=Clamp01(1-Abs(t-.98f)*3.58f);
                elevation+=r*(.21f*crest-.31f*bowl*bowl);
                weather+=crest*.34f-bowl*.46f;
            }
            return Bed+exposure*elevation;
        }

        // Elliptical shadow footprints follow the sun in FrontierShuttle.
        // On mobile this needs neither a realtime shadow map nor a decal pass.
        static float Shadow(Vector3 p)
        {
            float k=Lerp(.57f,1,InverseLerp(29,31.9f,Pad(p)));
            if(p.sqrMagnitude>75*75)return k;
            foreach(var site in landmarks)
            {
                var d=p-site.centre;
                float t=Clamp01((.819f*d.x-.574f*d.z)/(site.height*.83f));
                d.x-=t*site.height*.68f;
                d.z+=t*site.height*.48f;
                float u=Side(d)/site.width,v=Depth(d)/site.length;
                k=Min(k,Lerp(.54f,1,InverseLerp(.37f,1.56f,u*u+v*v+.51f*t*t)));
            }
            return k;
        }

        static void Regolith()
        {
            for(int i=0;i<Rows;i++)
            {
                float r=i<=42?27.8f+.67f*i:i<=52?55.94f+(i-42)*1.6f:71.94f+(i-52)*8.25f;
                for(int j=0;j<Sectors;j++)
                {
                    var p=Arc(j*360f/Sectors,r);
                    float shade=Shadow(p);
                    p.y=Height(p,out float weather);
                    Color32 tint=Color.Lerp(Rust,Dust,Clamp01(weather));
                    int ix=Relief.Put(p,Tint(tint,shade));
                    if(i==0)continue;
                    int next=j==Sectors-1?ix+1-Sectors:ix+1;
                    Relief.Face(ix-Sectors,ix,next);
                    Relief.Face(ix-Sectors,next,next-Sectors);
                }
            }
        }

        // At the minimum survey pitch the longest projection onto the
        // horizontal plane is height / tan(32 degrees). Keep the parapet
        // visible during a full orbit, even with a cliff in the foreground.
        static float Skyline(Vector3 p)
        {
            float approach=Pad(p)-29.25f;
            float limit=p.sqrMagnitude<51*51?13.5f:24;
            return Min(limit,approach*.62f);
        }

        // Re-use one contour across strata. Wide steps split alternating hard
        // sandstone caps and dark iron seams, with smaller teeth at their feet.
        sealed class CragBuilder
        {
            static readonly float[] shelf={0,.17f,.31f,.34f,.38f,.64f,.69f,.72f,.91f,.96f,1};
            static readonly float[] spread={1.28f,1.05f,.89f,.78f,.82f,.72f,.60f,.70f,.59f,.53f,.42f};
            static readonly float[] light={.61f,.88f,1.08f,.71f,.94f,1.04f,.69f,1.06f,.89f,1.10f,1.16f};
            readonly Vector3[] profile=new Vector3[16];
            readonly float[] relief=new float[16],erosion=new float[16];
            internal void Outcrop(Formation hill,bool near)
            {
                float u=Side(hill.centre),v=Depth(hill.centre);
                float h=hill.height,w=hill.width,d=hill.length;
                float yaw=Atan2(u,v)*Rad2Deg;
                Pillar(hill.centre,w,d,h,near?15:10,near);
                int fingers=near?5:3;
                for(int i=0;i<fingers;i++)
                {
                    float az=yaw+180+Range(-15,15)+(i-1)*70;
                    var ray=Arc(az);
                    var p=hill.centre+Basin(ray.x*w*.81f,ray.z*d*.81f);
                    if(Pad(p)<33.4f || (Depth(p)<0 && Abs(Side(p))<7.7f))continue;
                    float a=Range(.16f,.53f);
                    Pillar(p,w*a,d*a,h*Range(.21f,1.08f),near?8:6,near);
                }
            }

            void Pillar(Vector3 centre,float width,float depth,float height,int count,bool fine)
            {
                float phase=Range(0,360),taper=Range(.68f,1.16f);
                for(int i=0;i<count;i++)
                {
                    Vector3 n=Arc(phase+(i+Range(-.16f,.16f))*360/count);
                    float l=Range(.64f,1.06f)/Lerp(1,Max(Abs(n.x),Abs(n.z)),.58f);
                    profile[i]=Basin(n.x*width*l,n.z*depth*l);
                    relief[i]=Lerp(.64f,1.08f,InverseLerp(.76f,1,l));
                    erosion[i]=Range(-.085f,.08f);
                }
                float floor=Height(centre,out _);
                float top=floor+height;
                float bottom=Min(floor-1.6f,-1.34f);
                float angle=Range(-.17f,.17f);
                var paint=(Color32)Color.Lerp(Bronze,Ochre,Range(0,.66f));
                var lean=Arc(Range(0,360),Min(width,depth)*.16f);
                int prior=-1;
                for(int k=0;k<shelf.Length;k+=fine?1:2)
                {
                    int start=Cliffs.Vertices;
                    float t=shelf[k];
                    var tint=k==3 || k==6?Shale:k==10?Ochre:paint;
                    for(int i=0;i<count;i++)
                    {
                        Vector3 contour=profile[i];
                        float narrow=spread[k]*Range(.916f,1.084f)*Lerp(1,taper,t*t);
                        Vector3 p=centre+contour*narrow+lean*t;
                        float steep=Pad(p)-30.55f;
                        if(Depth(p)<0)steep=Min(steep,Abs(Side(p))-4.9f);
                        float y=Min(Skyline(p),top+angle*contour.x+height*erosion[i]);
                        // Keep the entire footprint below the deck, even where
                        // an irregular buttress would otherwise overhang it.
                        y=Min(y,Bed-.21f+Max(0,steep)*1.42f);
                        p.y=Lerp(bottom,y,t);
                        Cliffs.Put(p,Tint(tint,light[k]*relief[i]*Range(.94f,1.06f)));
                    }
                    if(prior>=0)Connect(prior,start,count);
                    prior=start;
                }
                var apex=centre+lean;
                apex.y=Min(Skyline(apex),top+height*.024f);
                int cap=Cliffs.Put(apex,Tint(Ochre,.91f));
                for(int i=0;i<count;i++)Cliffs.Face(cap,prior+i,prior+(i+1)%count);
            }
        }

        static void Connect(int lower,int upper,int count)
        {
            for(int i=0;i<count;i++)
            {
                int j=(i+1)%count;
                Cliffs.Face(lower+i,lower+j,upper+i);
                Cliffs.Face(lower+j,upper+j,upper+i);
            }
        }

        static void Scatter()
        {
            for(int k=0;k<516;k++)
            {
                Vector3 p;
                if(k<275)
                {
                    var a=landmarks[k%landmarks.Length];
                    var ring=Arc(Range(0,360),Range(1,1.52f));
                    p=a.centre+Basin(a.width*ring.x,a.length*ring.z);
                }
                else p=Arc(Range(0,360),Range(31,48));
                if(Pad(p)<31.48f || (Depth(p)<0 && Abs(Side(p))<5.4f))continue;
                float size=Range(.11f,1);
                size=.12f+size*size*.86f;
                float h=size*Range(.44f,1.05f);
                float y=Height(p,out _);
                var shade=Tint(Rust,Shadow(p)*Range(.72f,1.32f));
                int start=Cliffs.Vertices;
                float yaw=Range(0,360);
                for(int j=0;j<2;j++)
                for(int i=0;i<5;i++)
                {
                    var direction=Arc(yaw+i*72+j*8,Range(.66f,1)*size);
                    var vertex=p+direction*(j==0?1.26f:.74f);
                    vertex.y=j==0?y-.22f-.29f*h:y+h*Range(.35f,.83f);
                    vertex.y=Min(Skyline(vertex),vertex.y);
                    Cliffs.Put(vertex,j==0?Tint(shade,.61f):shade);
                }
                Connect(start,start+5,5);
                int top=Cliffs.Put(p+V(h),Tint(shade,1.17f));
                for(int i=0;i<5;i++)Cliffs.Face(top,start+5+i,start+5+(i+1)%5);
            }
        }

#if UNITY_EDITOR
        internal static void Verify()
        {
            if(Relief.Vertices!=Sectors*Rows || Cliffs.Vertices<5000 ||
                Cliffs.Vertices>65534 || Relief.Vertices>65534)
                throw new System.InvalidOperationException("Canyon / invalid mesh budget");
            for(int angle=0;angle<360;angle++)
            for(int r=28;r<=48;r++)
            {
                var p=Arc(angle,r);
                if((Pad(p)<=30.3f || Depth(p)<0 && Abs(Side(p))<=3.5f) &&
                   Abs(Height(p,out _)-Bed)>.001f)
                    throw new System.InvalidOperationException("Canyon / runway clearance");
            }
            Debug.Log("Frontier / Canyon / OK / "+Relief.Vertices+" terrain and "+Cliffs.Vertices+" rock vertices, 16 impacts, clear gate");
        }
#endif
    }

#if UNITY_EDITOR
    internal static void VerifyCanyon()=>CanyonFloor.Verify();
#endif
}
}
