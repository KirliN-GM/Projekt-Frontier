namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

internal static partial class ColonyModel
{
    // Shadowing baked into the landing apron. No additional light, material,
    // render target or pass is needed on mobile. Taller rooflines cast longer
    // penumbras in the opposite direction to the shader's fixed key light.
    static void Paving(ColonyMesh m,int[] levels)
    {
        const int steps=42;
        var shadows=new Vector3[5];
        for(int i=0;i<5;i++)
        {
            float reach=(i==0?1.64f:1.04f)+.034f*levels[i];
            shadows[i]=Plot((Facility)i)+P(.81f*reach,0,-.58f*reach);
        }
        for(int face=0;face<8;face++)
        {
            Vector3 a=Arc(face*45-22.5f,31.9f),b=Arc(face*45+22.5f,31.9f);
            for(int j=0;j<=steps;j++)
            for(int k=0;k<=j;k++)
            {
                var point=(a*(j-k)+b*k)*(1f/steps);
                float tone=1f;
                for(int i=0;i<5;i++)
                {
                    if(levels[i]==0)continue;
                    float r=(point-shadows[i]).sqrMagnitude;
                    float shadow=i==0?InverseLerp(15,27,r):InverseLerp(9,18,r);
                    tone=Min(tone,.34f+.66f*shadow);
                }
                if(levels[5]>0 && j>=steps-2)
                    tone*=Lerp(1f,.58f,(j-steps+2)*.5f);
                int ix=m.Put(point+V(.001f),Tint(Tile,tone));
                if(k==0)continue;
                m.Face(ix-j-1,ix-1,ix);
                if(k<j)m.Face(ix-j-1,ix,ix-j);
            }
        }
    }

    // The street network has a single level datum. Markings are thin flats;
    // collision-free routes are independent of the building upgrade meshes.
    static void Paint(ColonyMesh m,float x,float z,float w,float d,float h,Color32 paint)
    {
        m.Quad(P(x-w/2,h,z-d/2),P(x-w/2,h,z+d/2),
            P(x+w/2,h,z+d/2),P(x+w/2,h,z-d/2),paint);
    }

    static void Apron(ColonyMesh m,int[] levels)
    {
        m.Drum(V(-1.06f),32.18f,31.9f,1.06f,Tile,8);
        Paving(m,levels);
        Color32 tarmac=new(44,52,59,255), concrete=new(116,119,115,255);
        // Spokes lead to eight open service yards between the platforms.
        for(int i=0;i<8;i++)
        {
            float a=22.5f+i*45;
            m.Frame(Vector3.zero,a);
            Paint(m,0,20.55f,3.8f,15.1f,.024f,Iron);
            Paint(m,0,20.55f,3.43f,15.1f,.033f,tarmac);
            for(int s=-1;s<2;s+=2)
            {
                Paint(m,1.55f*s,19.5f,.088f,11.4f,.042f,Stone);
                Paint(m,2.1f*s,20.8f,.34f,10.3f,.035f,Skirt);
                for(int q=0;q<5;q++)
                    Paint(m,2.07f*s,16.3f+q*2.35f,.2f,.32f,.048f,q%2==0?Ocher:Steel);
            }
            for(int j=0;j<7;j++)Paint(m,0,15.3f+j*1.41f,.085f,.66f,.051f,Stone);
            Paint(m,0,14.31f,2.83f,.21f,.051f,Bone);
            Paint(m,0,24.51f,2.83f,.17f,.051f,Bone);
            // Raised power/data cabinets, protected by paired crash guards.
            for(int s=-1;s<2;s+=2)
            {
                m.Box(P(2.53f*s,.25f,22.64f),P(.55f,.49f,1.6f),Iron);
                m.Box(P(2.53f*s,.54f,22.64f),P(.59f,.11f,1.65f),Steel);
                m.Box(P(2.53f*s,.608f,22.3f),P(.35f,.034f,.17f),Aqua);
                for(int k=-1;k<=1;k+=2)
                {
                    m.Box(P(2.53f*s,.36f,22.64f+k),P(.64f,.7f,.17f),Ocher);
                    m.Box(P(2.53f*s,.55f,22.64f+k),P(.65f,.14f,.18f),Iron);
                }
            }
        }
        m.Frame(Vector3.zero);
        // Dual carriageway and the sheltered footpath around the central tower.
        m.Ring(V(.046f),9.2f,14.02f,Pitch,128);
        m.Ring(V(.061f),9.4f,13.8f,Skirt,128);
        m.Ring(V(.073f),9.5f,13.7f,tarmac,128);
        m.Ring(V(.081f),9.56f,9.66f,Bone,128);
        m.Ring(V(.081f),13.54f,13.64f,Bone,128);
        m.Ring(V(.083f),11.53f,11.67f,Ocher,128);
        for(int i=0;i<56;i++)
        {
            float a=i*360f/56;
            m.Stripe(V(.084f),11.28f,11.36f,Stone,a+.5f,a+3.1f,2);
            m.Stripe(V(.084f),11.84f,11.92f,Stone,a+.5f,a+3.1f,2);
        }
        m.Ring(V(.042f),7.08f,9.13f,Iron,96);
        m.Ring(V(.075f),7.22f,8.98f,concrete,96);
        m.Ring(V(.082f),8.80f,8.91f,Ocher,96);
        m.Ring(V(.082f),7.35f,7.44f,Stone,96);
        m.Stripe(V(.042f),24.68f,26.62f,Iron,242,568,160);
        m.Stripe(V(.073f),24.83f,26.47f,concrete,242,568,160);
        m.Stripe(V(.083f),26.22f,26.34f,Ocher,242,568,160);
        for(int i=0;i<8;i++)
        {
            float a=45*i;
            m.Frame(Vector3.zero,a);
            if(i%2==1)
            {
                Paint(m,0,6.12f,2.06f,2.68f,.053f,Skirt);
                Paint(m,0,6.24f,1.71f,2.41f,.074f,concrete);
                for(int j=0;j<4;j++)Paint(m,0,5.51f+j*.345f,1.54f,.089f,.087f,Steel);
            }
            else
            {
                Paint(m,0,24.45f,2.18f,1.94f,.038f,Iron);
                Paint(m,0,24.4f,1.92f,1.97f,.072f,concrete);
                // Bays on each side of an occupied or planned building.
                for(int s=-1;s<=1;s+=2)
                {
                    Paint(m,s*4.29f,17.1f,1.66f,2.45f,.037f,Iron);
                    for(int j=-1;j<2;j++)
                    {
                        m.Box(P(s*4.26f,.37f,17.1f+.67f*j),P(1.09f,.64f,.59f),j==0?Clay:Steel);
                        m.Box(P(s*4.26f,.705f,17.1f+.67f*j),P(.72f,.06f,.42f),j==0?Orange:Stone);
                    }
                }
            }
            if(i%2==0 || i==5)
            {
                // A flat 3.4 x 1.4 cargo pad mates with the truck lift.
                m.Box(P(0,.06f,14.45f),P(3.4f,.12f,1.4f),Iron);
                Paint(m,0,14.45f,2.54f,1.25f,.123f,Steel);
                for(int s=-1;s<=1;s+=2)
                {
                    Paint(m,s*1.44f,14.45f,.23f,1.23f,.128f,Ocher);
                    for(int j=0;j<4;j++)Paint(m,s*1.44f,14.03f+.29f*j,.23f,.12f,.135f,Pitch);
                    m.Box(P(s*1.77f,.39f,14.67f),P(.18f,.76f,.19f),Iron);
                    m.Box(P(s*1.77f,.8f,14.67f),P(.19f,.15f,.2f),i==5?Torch:Aqua);
                }
            }
            m.Frame(Vector3.zero,a+22.5f);
            for(int j=-2;j<=2;j++)Paint(m,j*.53f,25.64f,.22f,1.34f,.092f,Bone);
            // Recessed strips, lamp standards and floodlight heads.
            for(int s=-1;s<=1;s+=2)
            {
                Paint(m,s*2.18f,26.99f,.87f,.95f,.028f,Skirt);
                m.Box(P(s*2.18f,.28f,26.99f),P(.48f,.52f,.52f),Copper);
                m.Box(P(s*2.18f,1.28f,26.99f),P(.13f,2.31f,.16f),Iron);
                m.Box(P(s*2.18f,2.39f,26.82f),P(.73f,.17f,.54f),Steel);
                m.Box(P(s*2.18f,2.35f,26.52f),P(.60f,.10f,.11f),Ice);
            }
        }
        m.Frame(Vector3.zero);
        for(int i=0;i<3;i++)
        {
            float angle=i==0?45:i==1?135:315;
            m.Frame(Arc(angle,8.95f),angle);
            if(i<2)Solar(m);else Refinery(m);
        }
        m.Frame(Vector3.zero,225);
        m.Box(P(0,-.116f,30.0f),P(4.09f,.248f,8.08f),Skirt);
        for(int s=-1;s<=1;s+=2)
        {
            Paint(m,s*1.81f,30f,.11f,8,.021f,Ocher);
            Paint(m,s*1.17f,40.5f,.27f,13.0f,-.139f,Clay);
            for(int j=0;j<4;j++)
            {
                m.Box(P(s*2.56f,.23f,32+j*3.23f),P(.21f,.74f,.22f),Pitch);
                m.Box(P(s*2.56f,.6f,32+j*3.23f),P(.22f,.13f,.23f),Torch);
            }
        }
        m.Frame(Vector3.zero);
    }

    static void Solar(ColonyMesh m)
    {
        for(int j=0;j<3;j++)
        {
            float z=9.4f+2.36f*j;
            m.Box(P(0,.12f,z),P(6.6f,.135f,1.91f),Iron);
            for(int s=-1;s<=1;s+=2)
            {
                float x=s*1.56f;
                m.Box(P(x,.69f,z),P(.31f,1.21f,.31f),Pitch);
                var t=P(x,1.31f,z);
                var q=Quaternion.Euler(-22,0,0);
                m.Box(t,P(3.01f,.14f,1.99f),Silver,q);
                m.Box(t+q*V(.091f),P(2.89f,.052f,1.89f),Ink,q);
                for(int n=-2;n<=2;n++)m.Box(t+q*P(n*.53f,.13f,0),P(.03f,.025f,1.89f),Steel,q);
                m.Box(t+q*P(0,.13f,0),P(2.93f,.025f,.034f),Steel,q);
            }
        }
    }

    static void Refinery(ColonyMesh m)
    {
        m.Box(P(0,.15f,11.86f),P(5.31f,.19f,6.71f),Iron);
        for(int i=0;i<3;i++)
        {
            float z=10+i*1.84f;
            var q=Quaternion.Euler(0,0,-90);
            m.Drum(P(-2.2f,1.1f,z),.733f,.733f,4.4f,Silver,12,q);
            for(int s=-1;s<=1;s+=2)
            {
                m.Drum(P(2.24f*s,1.1f,z),.54f,.54f,.13f,Copper,12,q);
                m.Drum(P(1.3f*s,1.1f,z),.79f,.79f,.19f,Pitch,12,q);
                m.Box(P(1.3f*s,.48f,z),P(.44f,.51f,1.53f),Steel);
            }
        }
        m.Pipe(P(0,1.91f,9.81f),P(0,1.91f,14.4f),.095f,Orange);
    }
}
}


