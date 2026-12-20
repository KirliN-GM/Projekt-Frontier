namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

// Air traffic is cosmetic. Every moving part is sampled from the same clock,
// including during a paused mission and after re-opening a building panel.
internal sealed class AresAirfield : MonoBehaviour
{
    const float Cycle=29, Floor=.20f;
    static readonly Vector3 Pad=Arc(225,20.6f,Floor);
    static readonly Color32
        Black=new(21,26,34,255), Asphalt=new(52,63,69,255), Grey=new(99,114,119,255),
        Bone=new(220,219,196,255), Brass=new(245,174,48,255), Rust=new(212,81,35,255),
        Blue=new(42,112,139,255), Glass=new(46,111,128,109), Shade=new(36,39,42,255),
        Amber=new(251,156,58,41), Ice=new(116,237,254,41), Red=new(255,47,38,41),
        Green=new(90,255,162,41), Sand=new(189,126,82,255);

    Transform ship,jet,door,cargo,shadow,beacons,plumes,dust,paintA,paintB;
    readonly Transform[] scouts=new Transform[2], fans=new Transform[4], patches=new Transform[2];

    static Vector3 P(float x,float y,float z)=>new(x,y,z);
    static Vector3 H(float height)=>new(0,height,0);
    static Quaternion Turn(float degrees)=>Quaternion.Euler(0,degrees,0);
    static float Ease(float a)=>SmoothStep(0,1,a);
    static float Ramp(float t,float from,float to)=>Ease((t-from)/(to-from));

    internal static void Build(Transform root,Material alloy,int[] levels)
    {
        var pad=LandingStrip().Bake(root,"Ares / commercial apron",alloy);
        pad.localPosition=Pad;
        pad.localRotation=Turn(-90);
        var field=pad.gameObject.AddComponent<AresAirfield>();
        field.beacons=Lights().Bake(pad,"Landing strobes",alloy);
        field.ship=Carrier().Bake(pad,"Orbital freight / VTOL",alloy);
        field.paintA=Livery(Brass).Bake(field.ship,"Cargo / civil",alloy);
        field.paintB=Livery(Blue).Bake(field.ship,"Cargo / supply corps",alloy);
        field.door=RampDoor().Bake(field.ship,"Powered ramp",alloy);
        field.door.localPosition=P(0,.39f,-1.69f);
        field.cargo=Crate().Bake(pad,"Freight platform",alloy);
        field.plumes=Exhaust().Bake(field.ship,"VTOL engines",alloy);
        field.dust=Downwash().Bake(pad,"Landing wash",alloy);
        field.shadow=Contact().Bake(pad,"VTOL contact",alloy);
        field.jet=Patrol().Bake(root,"Northern patrol",alloy);
        field.scouts[0]=Surveyor().Bake(root,"Survey drone / east",alloy);
        field.scouts[1]=Instantiate(field.scouts[0],root,false);
        field.scouts[1].name="Survey drone / west";
        field.fans[0]=Impellers().Bake(field.scouts[0],"Ducted fans",alloy);
        for(int i=0;i<4;i++)
        {
            if(i!=0)field.fans[i]=Instantiate(field.fans[0],field.scouts[i/2],false);
            field.fans[i].localPosition=P(i%2==0?-.62f:.62f,0,0);
        }
        field.patches[0]=Contact().Bake(root,"Drone contact",alloy);
        field.patches[1]=Instantiate(field.patches[0],root,false);
        field.Update();
    }

    static ColonyMesh LandingStrip()
    {
        var m=new ColonyMesh(3400);
        m.Drum(H(-.2f),5.38f,5.23f,.16f,Black,32);
        m.Drum(H(-.04f),5.19f,5.14f,.04f,Asphalt,32);
        m.Ring(H(.005f),3.49f,3.54f,Grey,56);
        m.Ring(H(.008f),2.63f,2.77f,Bone,56);
        for(int i=0;i<32;i++)
        {
            float a=i*11.25f;
            m.Stripe(H(.008f),4.45f,4.90f,i%4==0?Brass:i%2==0?Black:Grey,a+.55f,a+10.7f,3);
            m.Stripe(H(.01f),3.14f,3.29f,i%4==0?Brass:Grey,a+1,a+7,2);
            if(i%2==0)
            {
                m.Box(Arc(a,5.09f,.056f),P(.55f,.15f,.30f),Black,Turn(a));
                m.Box(Arc(a,5.09f,.143f),P(.34f,.044f,.19f),i%4==0?Amber:Ice,Turn(a));
            }
        }
        m.Box(H(.01f),P(1.95f,.012f,.43f),Bone);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(P(s*.97f,.01f,0),P(.45f,.012f,2.99f),Bone);
            // Direction arrows at the four sectors, clear of the cargo lift.
            for(int i=0;i<4;i++)
            {
                float a=45+90*i;
                var q=Turn(a);
                for(int j=0;j<2;j++)
                {
                    Vector3 tip=Arc(a,3.54f+j*.42f,.021f);
                    m.Beam(tip,tip+q*P(s*.57f,0,.26f),.12f,.018f,Brass);
                }
            }
        }
        m.Box(P(0,.017f,-3.93f),P(1.46f,.022f,1.22f),Black);
        m.Box(P(0,.034f,-3.93f),P(1.11f,.016f,1.13f),Grey);
        for(int s=-1;s<=1;s+=2)
            for(int i=0;i<5;i++)
                m.Box(P(s*.645f,.042f,-4.39f+i*.23f),P(.12f,.024f,.112f),Brass,Turn(30));
        // Solar-powered signal stations, away from both the front gate and the inner road.
        for(int side=-1;side<=1;side+=2)
        {
            Vector3 p=Arc(45+side*90,4.78f);
            var tilt=Quaternion.Euler(26,0,0);
            m.Drum(p,.38f,.31f,.32f,Grey,8);
            m.Drum(p+H(.32f),.15f,.11f,1.15f,Brass,8);
            m.Box(p+H(.74f),P(1,.07f,.65f),Bone,tilt);
            m.Box(p+H(.74f)+tilt*H(.045f),P(.92f,.045f,.58f),Blue,tilt);
            for(int i=-1;i<=1;i++)m.Box(p+H(.74f)+tilt*P(i*.23f,.074f,0),P(.02f,.016f,.56f),Grey,tilt);
            m.Drum(p+H(1.47f),.19f,.16f,.12f,Black,8);
        }
        return m;
    }

    static ColonyMesh Lights()
    {
        var m=new ColonyMesh();
        for(int i=0;i<8;i++)m.Box(Arc(i*45,4.67f,.06f),P(.38f,.08f,.18f),Green,Turn(i*45));
        for(int side=-1;side<=1;side+=2)m.Drum(Arc(45+side*90,4.78f,1.59f),.14f,.11f,.17f,Red,8);
        return m;
    }

    static ColonyMesh Carrier()
    {
        var m=new ColonyMesh(2300);
        m.Box(P(0,.43f,-.21f),P(1.82f,.16f,2.96f),Black);
        m.Box(P(0,.90f,-.24f),P(1.82f,.93f,2.79f),Asphalt);
        m.Box(P(0,1.39f,-.27f),P(1.53f,.17f,2.71f),Bone);
        m.Box(P(0,.80f,1.67f),P(1.57f,.66f,1.21f),Bone,Quaternion.Euler(11,0,0));
        m.Box(P(0,1.18f,1.47f),P(1.46f,.42f,1.22f),Glass,Quaternion.Euler(18,0,0));
        m.Beam(P(0,1.56f,.91f),P(0,1.13f,2.17f),.064f,.07f,Black);
        m.Box(P(0,.83f,2.30f),P(1.26f,.19f,.1f),Black);
        for(int rib=0;rib<6;rib++)m.Box(P(0,1.501f,-1.19f+.19f*rib),P(.62f,.07f,.11f),Asphalt);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(P(s*.43f,.85f,2.37f),P(.29f,.08f,.052f),Ice);
            m.Beam(P(s*.76f,1.46f,.88f),P(s*.76f,1.07f,2.11f),.09f,.095f,Bone);
            m.Box(P(s*.81f,.82f,-1.65f),P(.31f,.98f,.15f),Bone);
            m.Box(P(s*.81f,1.1f,-1.735f),P(.12f,.12f,.045f),Red);
            m.Box(P(s*.83f,1.48f,-1.37f),P(.13f,.87f,.62f),Rust,Quaternion.Euler(-28,0,0));
            m.Box(P(s*1.41f,.92f,-.1f),P(1.14f,.22f,1.36f),Grey,Turn(-s*19));
            m.Box(P(s*1.84f,.74f,-.18f),P(.69f,.65f,2.83f),Black);
            m.Box(P(s*1.84f,1.09f,-.18f),P(.73f,.16f,2.3f),Bone);
            m.Box(P(s*2.19f,.83f,-.21f),P(.13f,.12f,.26f),s>0?Green:Red);
            for(int k=-1;k<=1;k+=2)
            {
                Vector3 p=P(s*1.84f,0,k*1.06f-.18f);
                m.Drum(p+H(.26f),.34f,.41f,.39f,Grey,10);
                m.Drum(p+H(1.06f),.45f,.39f,.20f,Asphalt,10);
                m.Drum(p+H(1.26f),.36f,.25f,.048f,Black,10);
                m.Ring(p+H(1.315f),.20f,.24f,Ice,12);
                m.Drum(p+H(1.315f),.13f,.096f,.046f,Grey,8);
                var skid=P(s*1.01f,.06f,k*1.09f);
                m.Beam(skid,skid+P(-s*.41f,.51f,0),.096f,.12f,Grey);
                m.Box(skid,P(.22f,.095f,.58f),Black);
            }
        }
        return m;
    }

    static ColonyMesh Livery(Color32 paint)
    {
        var m=new ColonyMesh();
        m.Box(P(0,1.51f,.57f),P(1.56f,.095f,.63f),paint);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(P(s*.81f,1.18f,-.30f),P(.31f,.52f,2.35f),paint);
            m.Box(P(s*1.84f,.93f,-.18f),P(.78f,.51f,1.23f),paint);
            for(int i=0;i<3;i++)m.Box(P(s*1.84f,1.203f,-.51f+.31f*i),P(.50f,.046f,.10f),Black);
        }
        return m;
    }
    static ColonyMesh RampDoor()
    {
        var m=new ColonyMesh();
        m.Box(H(.56f),P(1.22f,1.12f,.09f),Grey);
        for(int i=1;i<=5;i++)m.Box(H(.187f*i),P(.96f,.053f,.11f),Black);
        for(int s=-1;s<=1;s+=2)m.Box(P(s*.566f,.56f,0),P(.08f,1.12f,.123f),Brass);
        return m;
    }
    static ColonyMesh Crate()
    {
        var m=new ColonyMesh();
        m.Box(H(.31f),P(.86f,.62f,.76f),Rust);
        for(int s=-1;s<=1;s+=2)m.Box(P(.29f*s,.31f,0),P(.092f,.65f,.80f),Brass);
        m.Box(H(.634f),P(.31f,.025f,.24f),Bone);
        return m;
    }
    static ColonyMesh Exhaust()
    {
        var m=new ColonyMesh();
        for(int i=-1;i<=1;i+=2)
        for(int j=-1;j<=1;j+=2)
        {
            var p=P(1.84f*i,0,1.06f*j-.18f);
            m.Drum(p-H(1.04f),.035f,.25f,.73f,Amber,7);
            m.Drum(p-H(.43f),.22f,.33f,.43f,Ice,7);
        }
        return m;
    }
    static ColonyMesh Downwash()
    {
        var m=new ColonyMesh();
        for(int i=0;i<17;i++)
        {
            float a=360f*i/17;
            m.Stripe(H(.012f*(i%4)),.71f+.026f*(i%7),.76f+.026f*(i%7),
                i%2==0?Sand:Grey,a,a+3+i%11,3);
        }
        return m;
    }
    static ColonyMesh Contact()
    {
        var m=new ColonyMesh();
        m.Drum(Vector3.zero,1,1,0,Shade,16);
        m.Drum(H(.003f),.80f,.80f,0,Black,16);
        return m;
    }
    static ColonyMesh Patrol()
    {
        var m=new ColonyMesh();
        m.Box(P(0,.01f,.26f),P(.69f,.48f,3.54f),Grey);
        m.Box(P(0,.24f,1.25f),P(.64f,.38f,1.55f),Glass,Quaternion.Euler(12,0,0));
        m.Box(H(.27f),P(.48f,.05f,1.06f),Blue);
        m.Box(P(0,.38f,-1.45f),P(.12f,.89f,.67f),Bone,Quaternion.Euler(-33,0,0));
        for(int s=-1;s<=1;s+=2)
        {
            var a=P(s*.24f,0,1.13f);
            var b=P(s*2.52f,.13f,-.87f);
            var c=P(s*2.47f,.15f,-1.47f);
            var d=P(s*.24f,0,-.87f);
            if(s==1)m.Quad(a,b,c,d,Bone);else m.Quad(d,c,b,a,Bone);
            m.Beam(a,b,.12f,.14f,Asphalt);
            m.Beam(b,c,.17f,.18f,Rust);
            m.Box(P(s*.61f,.07f,-.57f),P(.39f,.39f,2.1f),Blue);
            m.Box(P(s*.61f,.07f,-1.71f),P(.23f,.23f,.26f),Ice);
            m.Box(b,P(.16f,.13f,.13f),s>0?Green:Red);
        }
        return m;
    }
    static ColonyMesh Surveyor()
    {
        var m=new ColonyMesh();
        m.Box(Vector3.zero,P(.55f,.39f,1.11f),Brass);
        m.Box(P(0,-.015f,.49f),P(.50f,.32f,.34f),Black);
        m.Box(P(0,.02f,.668f),P(.27f,.10f,.04f),Ice);
        m.Box(P(0,-.25f,.02f),P(.39f,.15f,.63f),Asphalt);
        m.Box(P(0,.214f,-.43f),P(.19f,.065f,.13f),Red);
        for(int s=-1;s<=1;s+=2)
        {
            var p=P(s*.62f,.01f,0);
            m.Drum(p-H(.10f),.34f,.39f,.16f,Asphalt,12);
            m.Ring(p+H(.068f),.28f,.39f,Bone,12);
            m.Drum(p+H(.065f),.09f,.07f,.075f,Blue,8);
        }
        return m;
    }
    static ColonyMesh Impellers()
    {
        var m=new ColonyMesh();
        for(int i=0;i<3;i++)m.Box(H(.1f),P(.52f,.042f,.051f),Grey,Turn(i*60));
        return m;
    }
    // The carrier faces west. Negative distances are the incoming leg, before
    // reaching the landing cross. Deceleration is continuous at the hover.
    static Vector3 Flight(float t)
    {
        float inbound=Max(0,1-t/8), outbound=Max(0,(t-21)/8);
        float z=104*(outbound*outbound-inbound*inbound);
        float cruise=z<0?Ramp(-z,17,53):Ramp(z,.5f,25.5f);
        // Change pilots outside even a fully zoomed-out and offset view.
        float far=Max(0,Abs(z)-44);
        z+=Sign(z)*far*far*.036f;
        float hover=1-Ramp(t,8,11)+Ramp(t,18,21);
        return P(0,4.9f*hover+27*cruise,z);
    }

    static Vector3 Orbit(float a)=>P(21*Sin(a),8.6f+.24f*Sin(2*a),12.4f+8.8f*Cos(a));
    static Vector3 Survey(float a,int i)=>P((i==0?18:-18)+6.15f*Sin(a),4.97f+.36f*Sin(2*a),6.5f*Cos(a));

    void Update()
    {
        float time=AresTime.Now;
        float t=Repeat(time,Cycle);
        var p=Flight(t);
        float speed=Min(1,Abs(p.z)*.061f);
        ship.SetLocalPositionAndRotation(p,Quaternion.Euler((p.z<0?6:-9)*speed,0,0));
        bool blue=Repeat(time,2*Cycle)>=Cycle;
        Show(paintA,!blue);Show(paintB,blue);
        float open=Ramp(t,11.3f,12.65f)-Ramp(t,16.3f,17.65f);
        door.localRotation=Quaternion.Euler(-108*open,0,0);
        // Roll the pallet down the ramp, then lower the dock lift.
        float unload=Ramp(t,12.65f,14.95f);
        float z=Lerp(-1.22f,-3.93f,unload);
        cargo.localPosition=P(0,.044f+.41f*Clamp01((z+2.94f)/1.21f)-.86f*Ramp(t,15.1f,16.18f),z);
        Show(cargo,t>12.65f && t<16.18f);
        Show(beacons,Repeat(time*1.68f,1)<.47f);
        Show(plumes,p.y>.02f);
        float power=Min(.98f,(p.y+.2f)*.82f)*(.92f+.07f*Sin(time*28));
        plumes.localPosition=H(.277f);plumes.localScale=P(1,power,1);
        // Only project a contact patch above the flat portion of the pad.
        float contact=1-Ramp(Abs(p.z),.55f,2.4f);
        Show(shadow,contact>0);
        shadow.localScale=P(1.44f*contact,1,1.96f*contact);
        shadow.localPosition=P(.12f+.09f*p.y,.032f,p.z-.11f*p.y);
        Show(dust,p.y>.15f && p.y<2.8f);
        float radius=2.4f+2.24f*Repeat(t*1.37f,1);
        dust.localPosition=H(.064f);
        dust.localScale=P(radius,1,radius);dust.localRotation=Turn(time*38);
        float a=time*(2*PI/20)+.64f;
        jet.SetLocalPositionAndRotation(Orbit(a),
            Quaternion.LookRotation(P(21*Cos(a),.48f*Cos(2*a),-8.8f*Sin(a)))*Quaternion.Euler(0,0,-12-9*Cos(2*a)));
        for(int i=0;i<2;i++)
        {
            float phase=(i==0?1:-1)*time*(2*PI/(13+i*3))+.74f+i*2.7f;
            Vector3 at=Survey(phase,i);
            var heading=Quaternion.LookRotation(P(Cos(phase),0,-Sin(phase))*(i==0?1:-1));
            scouts[i].SetLocalPositionAndRotation(at,heading*Quaternion.Euler(5,0,i==0?-9:9));
            patches[i].localPosition=P(at.x+.65f,.098f,at.z-.38f);
            patches[i].localScale=P(.54f,1,.43f);
            for(int j=0;j<2;j++)fans[2*i+j].localRotation=Turn((j==0?1:-1)*time*651);
        }
    }

    static void Show(Transform part,bool visible)
    {
        if(part.gameObject.activeSelf!=visible)part.gameObject.SetActive(visible);
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        static void Check(bool valid,string what)
        {
            if(!valid)throw new System.InvalidOperationException("Frontier / Airfield / "+what);
        }
        Check(Flight(0).z < -230 && Flight(Cycle).z > 230,"changing shifts off camera");
        Check(Flight(8).y==4.9f && Flight(11)==Vector3.zero && Flight(14)==Vector3.zero &&
              Flight(18)==Vector3.zero && Flight(21).y==4.9f,"touchdown and lift");
        for(int k=0;k<=1740;k++)
        {
            float t=k/60f;
            Vector3 p=Flight(t);
            var world=Pad+Turn(-90)*p;
            float radius=Vector2.Distance(Vector2.zero,new Vector2(world.x,world.z));
            Check(p.y>=0 && (p.y>=4.8f || p.z==0),"hover above gate");
            Check(radius<29 || p.y>14,"cliff approach");
            Check(radius<47 || p.y>25,"distant ridge");
            var plane=Orbit(t);
            Check(plane.z>3 && plane.y>8 && plane.sqrMagnitude<29*29,"patrol");
            for(int i=0;i<2;i++)
            {
                var drone=Survey(t,i);
                Check(Abs(drone.z)<7 && drone.y>4.5f && drone.y<5.4f,"survey lanes");
                Check((world-drone).sqrMagnitude>6*6,"cargo separation");
            }
        }
        Debug.Log("Frontier / Airfield / OK / landing, service, takeoff, patrol, two survey lanes");
    }
#endif
}
}

