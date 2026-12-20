namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

// Angles start on the +Z side. The approach along 225 degrees keeps the
// entrance, tower, communications mast and four construction plots readable.
internal static partial class ColonyModel
{
    internal const float Rampart=29f, DistrictRadius=19.5f;
    static readonly Color32
        Pitch=new(17,24,33,255), Iron=new(41,52,61,255), Skirt=new(65,74,79,255),
        Steel=new(105,115,116,255), Stone=new(153,144,122,255), Silver=new(169,176,168,255),
        Bone=new(208,204,182,255), Tile=new(89,86,80,255), Clay=new(133,83,60,255),
        Orange=new(231,115,42,255), Ocher=new(240,170,54,255), Copper=new(162,68,33,255),
        Ink=new(22,51,74,255), Petrol=new(36,111,125,255), Red=new(177,55,34,255),
        Lens=new(27,62,81,109), Aqua=new(63,223,236,41), Ice=new(171,234,244,41),
        Torch=new(255,154,58,41), Stop=new(255,60,47,41), Lemon=new(245,207,100,41),
        Highlight=new(83,233,200,41), Dim=new(86,109,117,41);

    static Vector3 P(float x,float y,float z)=>new Vector3(x,y,z);
    static Vector3 V(float h)=>new Vector3(0,h,0);
    static Quaternion Turn(float degrees)=>Quaternion.Euler(0,degrees,0);
    static float Bearing(Facility f)=>f switch {
        Facility.Warehouse=>270,Facility.Armory=>180,Facility.Radar=>0,
        Facility.Technology=>90,_=>225
    };
    internal static Vector3 Plot(Facility slot) => slot switch {
        Facility.Command=>Vector3.zero,
        Facility.Walls=>Arc(225,Rampart),
        _=>Arc(Bearing(slot),DistrictRadius)
    };
    static Color32 Tint(Color32 c,float k)=>new((byte)Clamp(c.r*k,0,255),
        (byte)Clamp(c.g*k,0,255),(byte)Clamp(c.b*k,0,255),c.a);

    internal static void Build(Transform root,int[] levels,Facility selected)
    {
        var shader=Resources.Load<Shader>("FrontierShuttle");
        var alloy=new Material(shader){name="Citadel / worn alloy"};
        alloy.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        var soil=new Material(Resources.Load<Shader>("AresBasin")){name="Citadel / iron oxide"};
        soil.SetTexture("_Wear",Resources.Load<Texture2D>("DuneSandField"));
        Canyon(root,soil);
        var streets=new ColonyMesh(36000);
        Apron(streets,levels);
        streets.Bake(root,"Ares / transit district",alloy);
        var deck=new ColonyMesh(42000);
        for(int i=0;i<5;i++)
        {
            Facility f=(Facility)i;
            int level=Clamp(levels[i],0,20);
            var position=Plot(f);
            // The local -Z airlock faces its loading bay on the freight road.
            float yaw=i==0?45:Bearing(f);
            deck.Frame(position,yaw);
            District(deck,f,level,selected==f);
            if(i==(int)Facility.Radar && level>0)
            {
                var dish=new ColonyMesh(1800);
                Reflector(dish,level);
                var relay=dish.Bake(root,"Relay / scan",alloy);
                relay.localPosition=position+V(MastHeight(level));
                relay.gameObject.AddComponent<OutpostScanner>();
            }
        }
        deck.Frame(Vector3.zero);
        deck.Bake(root,"Ares / districts",alloy);
        var bastion=new ColonyMesh(32000);
        BuildPerimeter(root,levels,selected,bastion,alloy);
        bastion.Bake(root,"Ares / fortifications",alloy);
        AresAirfield.Build(root,alloy,levels);
        AresConvoys.Build(root,alloy,levels);
        AresCrew.Build(root,alloy,levels);
    }

    static void District(ColonyMesh m,Facility f,int level,bool focus)
    {
        bool hq=f==Facility.Command;
        float reach=hq?5.0f:4.29f;
        int n=hq?16:12;
        m.Drum(V(.002f),reach+.24f,reach+.24f,0,Pitch,n);
        m.Drum(V(.01f),reach+.16f,reach-.01f,.16f,Skirt,n);
        m.Drum(V(.17f),reach-.01f,reach-.01f,.042f,level==0?Tile:Steel,n);
        m.Drum(V(.212f),reach-.20f,reach-.20f,.016f,level==0?Skirt:Iron,n);
        float track=reach-.27f;
        for(int i=0;i<n;i++)
        {
            float a=i*360f/n;
            m.Stripe(V(.235f),track-.12f,track,a%90==0 ? Ocher : Steel,a+2,a+360f/n-2,4);
        }
        // Segmented beacons are visible even when the central part of a building
        // is hidden by the neighbouring roof during an orbit.
        if(focus)
        {
            m.Ring(V(.248f),reach+.13f,reach+.195f,Highlight,56);
            for(int i=0;i<4;i++)m.Stripe(V(.25f),reach-.12f,reach+.20f,Highlight,90*i-14,90*i+14,6);
        }
        if(level==0){PlotMarkers(m,f);return;}
        switch(f)
        {
            case Facility.Command: Headquarters(m,level);break;
            case Facility.Warehouse: Store(m,level);break;
            case Facility.Armory: Foundry(m,level);break;
            case Facility.Radar: Relay(m,level);break;
            case Facility.Technology: Science(m,level);break;
        }
        // A service ring is fitted plate by plate; four separate five-plate bays.
        // Partial batches stay visible, including the final upgrade of a tier.
        for(int i=0;i<20;i++)
        {
            float a=106+7.4f*i+4f*(i/5);
            m.Stripe(V(.261f),reach-.57f,reach-.33f,i<level?Ocher:Pitch,a,a+5.7f,2);
            if(i<level)m.Stripe(V(.278f),reach-.55f,reach-.47f,Lemon,a+.4f,a+5.3f,2);
        }
    }

    static void PlotMarkers(ColonyMesh m,Facility f)
    {
        m.Ring(V(.24f),1.68f,1.76f,Steel,32);
        for(int i=0;i<4;i++)
        {
            float a=i*90f;
            m.Stripe(V(.25f),1.65f,1.80f,Bone,a+10,a+37,5);
            m.Stripe(V(.251f),3.49f,3.7f,Stone,a-27,a+27,8);
            var point=Arc(45+a,3.21f,.242f);
            m.Drum(point,.29f,.22f,.24f,Pitch,8);
            m.Drum(point+V(.24f),.18f,.18f,.24f,Ocher,8);
            m.Drum(point+V(.48f),.165f,.14f,.13f,Torch,8);
            var q=Turn(a);
            m.Box(q*P(-.95f,.251f,2.25f),P(2.64f,.02f,.075f),Silver,q);
            for(int j=0;j<4;j++)m.Box(q*P(.93f+j*.29f,.26f,2.74f),P(.15f,.018f,.61f),
                Ocher,Turn(a+24));
        }
        // Individual construction signs stencilled on the pad: crate, twin
        // barrels, communications dish or three-cell research symbol.
        if(f==Facility.Warehouse)
        {
            m.Box(V(.27f),P(2.07f,.04f,1.76f),Stone);
            m.Box(V(.30f),P(1.70f,.035f,1.39f),Iron);
            for(int side=-1;side<=1;side+=2)
                m.Beam(P(-.89f,.34f,.78f*side),P(.89f,.34f,-.78f*side),.18f,.02f,Bone);
        }
        else if(f==Facility.Armory)
        {
            m.Box(P(0,.27f,.76f),P(1.62f,.04f,.47f),Bone);
            for(int side=-1;side<=1;side+=2)
            {
                m.Box(P(side*.41f,.275f,0),P(.27f,.05f,1.74f),Silver);
                m.Box(P(side*.41f,.29f,-.91f),P(.43f,.04f,.57f),Bone);
            }
        }
        else if(f==Facility.Radar)
        {
            m.Drum(P(0,.27f,-.60f),.33f,.33f,0,Bone);
            for(int i=0;i<3;i++)m.Stripe(P(0,.28f,-.60f),.56f+i*.53f,.78f+i*.53f,Bone,-49,49,10);
        }
        else for(int i=0;i<3;i++)
        {
            var a=Arc(120*i,.85f,.28f);
            var b=Arc(120*(i+1),.85f,.28f);
            m.Drum(a,.45f,.45f,0,Bone,6);
            m.Drum(a+V(.023f),.26f,.26f,0,Iron,6);
            m.Beam(a,b,.12f,.019f,Silver);
        }
    }

#if UNITY_EDITOR
    internal static void VerifyArchitecture()
    {
        var test=new ColonyMesh(18000);
        for(int k=0;k<5;k++)
        {
            int before=-1;
            for(int level=0;level<=20;level++)
            {
                test.ResetGeometry();
                District(test,(Facility)k,level,false);
                if(k==(int)Facility.Radar && level>0)Reflector(test,level);
                test.Check(k+" / "+level);
                if(level>1 && test.Vertices==before)
                    throw new System.InvalidOperationException("Identical building topology "+k+" at "+level);
                before=test.Vertices;
            }
        }
        Debug.Log("Frontier / Architecture / OK / five plots, 100 visual stages");
    }
#endif
}
}

