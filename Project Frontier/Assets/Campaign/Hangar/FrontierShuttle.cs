namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Kestrel 07, utility lander. All coordinates are in metres with +Z forward.
// The animation uses the same hinge, slope and deck as ShuttleFlight.Drive.
[DisallowMultipleComponent]
public sealed partial class FrontierShuttle : MonoBehaviour
{
    const float RampLength=2.24f, Drop=.89f;
    public static readonly Vector3 RampHinge=new(0,.92f,-3f);
    public static readonly Vector3 RampFoot=RampHinge+new Vector3(0,-Drop,-Sqrt(RampLength*RampLength-Drop*Drop));
    public static readonly Vector3 Cabin=new(0,.92f,-1.85f);
    public float GroundY;
    static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward,O=Vector3.zero;
    static Vector3 P(float x,float y,float z)=>new(x,y,z);

    // Paint alpha indexes the existing alloy, glass, running light and motor shader.
    static readonly Color32
        Gold=new(255,176,40,254), Ochre=new(206,122,22,253), Honey=new(255,202,79,252),
        Stripe=new(161,54,42,251), Porcelain=new(222,221,202,255),
        Alloy=new(161,162,159,255), Steel=new(87,96,109,255), Slate=new(59,69,81,255),
        Carbon=new(34,40,49,255), Black=new(14,18,22,255), Rubber=new(25,27,30,255),
        Glass=new(30,81,121,110), Ice=new(77,235,246,42), Red=new(255,52,18,42),
        Lamp=new(255,238,179,42), Drive=new(255,148,63,14), Flame=new(255,231,173,14);
    static readonly int Power=Shader.PropertyToID("_Power");
    static readonly Vector3 RamSeat=P(0,1.34f,-3.18f), RamTip=P(0,1.525f,-.138f);
    static readonly Vector3 Trunnion=P(0,2.025f,-2.14f);
    const float JackX=.951f, PodX=2.35f, JetX=2.19f, Bell=1.367f;
    static Vector3 FrontJet(int s)=>P(s*JetX,.702f,.64f);
    static Vector3 PodJet(int s)=>P(s*PodX,0,-Bell);
    static readonly float GateAngle=-Acos(-Drop/RampLength)*Rad2Deg;

    Material plate, flare;
    readonly List<Mesh> owned=new(7);
    Transform legs, door, sleeves, pistons, motors;
    Mesh exhaust;
    Camera lens;
    float throttle,hover;

    public static FrontierShuttle Create() => Create(false);
    internal static FrontierShuttle Create(bool preview)
    {
        var ship=new GameObject("Kestrel 07 | rescue lander").AddComponent<FrontierShuttle>();
        ship.PaintIndex=SavedPaint;
        if(preview)ship.recolourable=new(7);
        ship.plate=new Material(Resources.Load<Shader>("FrontierShuttle")) {name="Kestrel / enamel"};
        ship.plate.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        var model=new Builder(ship);
        model.Fuselage();
        for(int s=-1;s<=1;s+=2)model.Boom(s);
        model.Finish("Armoured pressure hull");
        for(int s=-1;s<=1;s+=2)model.Nacelle(s);
        ship.motors=model.Finish("Twin tilt jets");
        ship.motors.localPosition=Trunnion;
        model.Struts();
        ship.legs=model.Finish("Retracting landing sleds");
        model.Gate();
        ship.door=model.Finish("Hydraulic boarding ramp");
        ship.door.localPosition=RampHinge;
        model.Rams(false);
        ship.sleeves=model.Finish("Gate hydraulic sleeves");
        ship.sleeves.localPosition=RamSeat;
        model.Rams(true);
        ship.pistons=model.Finish("Gate chrome pistons");
        if(!preview)ship.CreateGlow();
        else
        {
            ship.enabled=false;
            model.PreviewPad();
            model.Finish("Kestrel / turntable");
        }
        ship.Pose(0,1,0);
        return ship;
    }

    public void Pose(float power,float gear,float ramp)
    {
        throttle=Clamp01(power);
        plate.SetFloat(Power,throttle);
        // Vector the rear pair before contact, then deploy the feet. At launch
        // the feet retract first, while the ship is still lifting vertically.
        float extension=Clamp01(gear);
        hover=SmoothStep(0,1,InverseLerp(0,.8f,extension));
        motors.localRotation=Quaternion.AngleAxis(-90f*hover,X);
        legs.localPosition=Y*(.71f*(1-SmoothStep(0,1,InverseLerp(.2f,1,extension))));
        door.localRotation=Quaternion.AngleAxis(GateAngle*Clamp01(ramp),X);
        // Two fixed-length cylinders slide through their sleeves, so the end
        // pins remain on both hinges even when a cutscene is skipped.
        Vector3 tip=RampHinge+door.localRotation*RamTip;
        Vector3 axis=tip-RamSeat;
        var hinge=Quaternion.AngleAxis(Atan2(axis.z,axis.y)*Rad2Deg,X);
        sleeves.localRotation=hinge;
        pistons.localRotation=hinge;
        pistons.localPosition=tip;
    }

#if UNITY_EDITOR
    internal static void VerifyModel()
    {
        var ship=Create();
        try
        {
            void Check(bool ok,string part)
            {
                if(!ok)throw new System.InvalidOperationException("Frontier / Kestrel / "+part);
            }
            Check(ship.plate.shader.isSupported && ship.flare.shader.isSupported,"shaders");
            foreach(var mesh in ship.owned)
                Check(mesh.vertexCount<65535 && (mesh==ship.exhaust || mesh.vertexCount>0),mesh.name);
            ship.Pose(1,0,0);
            Check(Vector3.Dot(ship.motors.forward,Z)>.999f && ship.legs.localPosition.y>.7f,"cruise");
            for(int i=0;i<=24;i++)
            {
                float t=i/24f;
                ship.Pose(1-t,1,t);
                var pin=ship.door.TransformPoint(RamTip);
                Check((ship.pistons.position-pin).sqrMagnitude<.000001f,"ram tracking");
                float travel=Vector3.Dot(pin-ship.sleeves.position,ship.sleeves.up);
                Check(travel>1.04f && travel<1.88f,"ram stroke");
            }
            Check((ship.door.TransformPoint(Y*RampLength)-RampFoot).sqrMagnitude<.000001f,"ramp endpoint");
            Check(Vector3.Dot(ship.motors.forward,Y)>.999f && ship.legs.localPosition.y==0,"vertical thrust");
            ship.Pose(1,0,0);
            Check(ship.door.up.y>.999f,"gate closed");
            Debug.Log("Frontier / Kestrel / OK / landing, ramp, hydraulics, VTOL, takeoff");
        }
        finally
        {
            ship.gameObject.SetActive(false);
            Destroy(ship.gameObject);
        }
    }
#endif

    Transform Part(Mesh mesh,Material mat)
    {
        owned.Add(mesh);
        var go=new GameObject(mesh.name,typeof(MeshFilter),typeof(MeshRenderer));
        go.transform.SetParent(transform,false);
        go.GetComponent<MeshFilter>().sharedMesh=mesh;
        var r=go.GetComponent<MeshRenderer>();
        r.sharedMaterial=mat;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.receiveShadows=false;
        return go.transform;
    }

    void OnDestroy()
    {
        foreach(var mesh in owned) if(mesh) Destroy(mesh);
        if(plate) Destroy(plate);
        if(flare) Destroy(flare);
    }

    sealed partial class Builder
    {
        readonly FrontierShuttle ship;
        readonly List<Vector3> v=new(22000);
        readonly List<Color32> c=new(22000);
        readonly List<int> t=new(34000);
        static readonly Vector2[] edge={
            new(1,.58f),new(.67f,1),new(-.67f,1),new(-1,.58f),
            new(-1,-.58f),new(-.67f,-1),new(.67f,-1),new(1,-.58f)
        };
        public Builder(FrontierShuttle owner)=>ship=owner;

        public Transform Finish(string name)
        {
            var mesh=new Mesh{name=name};
            mesh.SetVertices(v);
            bool workshop=ship.recolourable!=null;
            if(workshop)ship.recolourable.Add((mesh,c.ToArray()));
            if(ship.PaintIndex!=0)
            {
                var paint=Paints[ship.PaintIndex];
                for(int i=0;i<c.Count;i++)c[i]=paint.Apply(c[i]);
            }
            mesh.SetColors(c);mesh.SetTriangles(t,0);
            mesh.RecalculateNormals();
            mesh.UploadMeshData(!workshop);
            v.Clear();c.Clear();t.Clear();
            return ship.Part(mesh,ship.plate);
        }

        void Face(Vector3 a,Vector3 b,Vector3 d,Vector3 e,Color32 paint)
        {
            int k=v.Count;
            v.Add(a);v.Add(b);v.Add(d);v.Add(e);
            for(int i=0;i<4;i++) c.Add(paint);
            t.Add(k);t.Add(k+1);t.Add(k+2);t.Add(k);t.Add(k+2);t.Add(k+3);
        }

        void Box(Vector3 p,float w,float h,float l,Color32 paint,float pitch=0,float yaw=0,float roll=0)
        {
            var q=Quaternion.Euler(pitch,yaw,roll);
            Brick(p,q*X*(w*.5f),q*Y*(h*.5f),q*Z*(l*.5f),paint);
        }

        void Line(Vector3 a,Vector3 b,float w,Color32 paint)
        {
            var d=b-a;
            var q=Quaternion.LookRotation(d,Abs(d.normalized.y)>.94f?Z:Y);
            Brick((a+b)*.5f,q*X*(w*.5f),q*Y*(w*.5f),d*.5f,paint);
        }

        void Brick(Vector3 p,Vector3 a,Vector3 b,Vector3 d,Color32 tint)
        {
            Pair(a,b,d);Pair(b,d,a);Pair(d,a,b);
            void Pair(Vector3 x,Vector3 y,Vector3 z)
            {
                Face(p+z-x-y,p+z+x-y,p+z+x+y,p+z-x+y,tint);
                Face(p-z+x-y,p-z-x-y,p-z-x+y,p-z+x+y,tint);
            }
        }

        // Eight-sided station loft with hard edges and planar caps.
        void Hull(Vector3 a,float x,float y,Vector3 b,float w,float h,Color32 paint,bool openRear=false,bool openFront=false)
        {
            Vector3 p=default,q=default;
            for(int i=0;i<=8;i++)
            {
                var e=edge[i%8];
                Vector3 u=a+P(x*e.x,y*e.y,0),z=b+P(w*e.x,h*e.y,0);
                if(i!=0) Face(p,u,z,q,paint);
                p=u;q=z;
            }
            if(openRear && openFront)return;
            int k=v.Count;
            foreach(var e in edge)
            {
                v.Add(a+P(x*e.x,y*e.y,0));v.Add(b+P(w*e.x,h*e.y,0));
                c.Add(paint);c.Add(paint);
            }
            for(int i=2;i<14;i+=2)
            {
                if(!openRear){t.Add(k); t.Add(k+i+2); t.Add(k+i);}
                if(!openFront){t.Add(k+1); t.Add(k+i+1); t.Add(k+i+3);}
            }
        }

        void Tube(Vector3 a,Vector3 b,float radius,float next,Color32 paint,int count=10)
        {
            var axis=(b-a).normalized;
            var q=Quaternion.LookRotation(axis,Abs(axis.y)>.94f?Z:Y);
            var u=q*X;var w=q*Y;
            var p=a+u*radius;var r=b+u*next;
            // Each angular section has a hard normal. The caps share vertices.
            int k=v.Count;
            for(int i=0;i<count;i++)
            {
                float angle=2*PI*i/count;
                Vector3 d=u*Cos(angle)+w*Sin(angle);
                v.Add(a+d*radius);v.Add(b+d*next);
                c.Add(paint);c.Add(paint);
                if (i<2)continue;
                int j=k+2*i;
                t.Add(k);t.Add(j);t.Add(j-2);
                t.Add(k+1);t.Add(j-1);t.Add(j+1);
            }
            for(int i=1;i<=count;i++)
            {
                int j=k+2*(i%count);
                Face(p,v[j],v[j+1],r,paint);
                p=v[j];r=v[j+1];
            }
        }

        // Segmented feed hoses with stepped ferrules and spanner flats.
        void Hose(Vector3 a,Vector3 b,float radius,int bands)
        {
            var d=b-a;
            Tube(a,b,radius,radius,Rubber);
            var lip=d.normalized*radius*.2f;
            for(int i=0;i<bands;i++)
            {
                var point=a+d*((.5f+i)/bands);
                Tube(point-lip,point+lip,1.12f*radius,1.12f*radius,
                    i==0 || i==bands-1?Alloy:Slate);
            }
        }

        // A layered pressure shell and raised flight deck. All eight facets
        // of the windscreen meet the matching edges on the armoured visor.
        public void Fuselage()
        {
            // The through-section remains hollow from the boarding sill through
            // the freight racks to the flight deck. A shallow keel clears its floor.
            Hull(P(0,1.945f,-1.15f),1.454f,1.288f,P(0,1.885f,1.69f),1.31f,1.146f,Slate,true,true);
            Hull(P(0,1.019f,.91f),1.377f,.145f,P(0,1.41f,4.14f),.936f,.189f,Carbon,true);
            Hull(P(0,2.092f,.63f),1.42f,1.005f,P(0,2.11f,2.48f),1.237f,.975f,Gold,true);
            Hull(P(0,2.11f,2.46f),1.25f,.977f,P(0,1.937f,4.083f),.713f,.456f,Gold);
            // Octagonal sky glass, raked bridge pillars and sill armour.
            Hull(P(0,2.333f,2.712f),1.221f,.748f,P(0,2.172f,4.206f),.975f,.747f,Carbon);
            Hull(P(0,2.342f,2.866f),1.197f,.731f,P(0,2.177f,4.32f),.952f,.662f,Glass);
            Hull(P(0,2.171f,4.29f),.973f,.689f,P(0,2.171f,4.34f),.947f,.665f,Ochre);
            Hull(P(0,2.17f,4.341f),.885f,.605f,P(0,2.17f,4.348f),.874f,.592f,Glass);
            Box(P(0,1.98f,4.356f),1.762f,.114f,.085f,Ochre);
            Box(P(0,2.094f,4.369f),.044f,.98f,.054f,Carbon);
            Line(P(0,3.088f,2.82f),P(0,2.88f,4.30f),.081f,Gold);
            Hull(P(0,1.38f,3.73f),.93f,.234f,P(0,1.421f,4.269f),.72f,.125f,Steel);
            Box(P(0,1.42f,4.28f),.978f,.084f,.052f,Carbon);
            Box(P(0,1.42f,4.312f),.329f,.026f,.019f,Ice);
            for(int s=-1;s<=1;s+=2)
            {
                Line(P(.819f*s,3.10f,2.694f),P(.631f*s,2.859f,4.329f),.086f,Gold);
                Line(P(1.235f*s,2.773f,2.65f),P(.951f*s,2.575f,4.33f),.096f,Honey);
                Line(P(1.189f*s,1.864f,2.756f),P(.947f*s,1.765f,4.341f),.129f,Gold);
                Line(P(1.196f*s,2.74f,2.88f),P(1.14f*s,1.838f,3.10f),.099f,Ochre);
                Line(P(1.043f*s,2.613f,3.806f),P(1.026f*s,1.816f,3.901f),.067f,Gold);
                Box(P(s*.476f,2.016f,4.403f),.326f,.151f,.071f,Black);
                Box(P(s*.476f,2.024f,4.448f),.251f,.082f,.025f,Lamp);
                for(int i=0;i<3;i++)
                    Box(P(s*(.408f+.064f*i),1.708f,4.357f),.023f,.108f,.015f,Steel,0,0,s*21);
                Line(P(1.27f*s,1.314f,1.355f),P(.816f*s,1.379f,4.15f),.182f,Ochre);
                Line(P(1.205f*s,1.187f,1.355f),P(.807f*s,1.316f,4.07f),.132f,Black);
                // Oval comms blisters, split-colour rim, ribbed radome and recessed ports.
                var cheek=P(1.303f*s,2.247f,2.027f);
                void Boss(float x,float depth,float r,float end,Color32 color)=>
                    Tube(cheek+X*(s*x),cheek+X*(s*depth),r,end,color,18);
                Boss(-.28f,.082f,.67f,.66f,Ochre);
                Boss(.079f,.111f,.622f,.603f,Alloy);
                Boss(.106f,.175f,.582f,.514f,Carbon);
                Boss(.172f,.201f,.487f,.404f,Slate);
                Boss(.201f,.222f,.329f,.293f,Steel);
                Boss(.224f,.234f,.196f,.188f,Black);
                Boss(.233f,.251f,.102f,.099f,s<0?Red:Ice);
                for(int i=0;i<7;i++)
                {
                    float a=PI*(.695f+.092f*i);
                    var lug=cheek+P(s*.159f,.529f*Sin(a),.529f*Cos(a));
                    Tube(lug,lug+X*(s*.052f),.034f,.028f,Black,6);
                }
                for(int i=0;i<4;i++)
                {
                    // Flush deck service grilles beside the bridge.
                    Box(P(s*(1.053f-.009f*i),2.918f,2.198f+i*.119f),.173f,.065f,.067f,Slate,0,0,-s*44);
                    Box(P(s*(1.322f-.018f*i),1.493f,1.819f+i*.207f),.065f,.25f,.132f,Carbon,19,0,-s*29);
                }
                // Fuel ducts from the armoured cabin to the main power pack.
                Hose(P(1.325f*s,2.641f,-1.61f),P(1.45f*s,2.53f,1.86f),.142f,9);
                Hose(P(.95f*s,3.048f,-1.37f),P(.837f*s,2.87f,1.76f),.125f,11);
                Box(P(.526f*s,3.092f,1.86f),.479f,.144f,.743f,Slate,0,0,-4*s);
                for(int i=0;i<5;i++)
                    Box(P(.527f*s,3.157f,1.62f+i*.118f),.403f,.046f,.074f,Steel,19,0,-4*s);
            }
            Box(P(0,3.095f,2.276f),.397f,.113f,.171f,Carbon);
            for(int i=-1;i<=1;i++)Box(P(.099f*i,3.107f,2.367f),.061f,.037f,.024f,Ice);

            Bay();
            // The broad yellow dorsal tank is visibly separate from the cockpit.
            Hull(P(0,3.257f,-2.945f),1.41f,.16f,P(0,3.188f,.879f),1.325f,.143f,Carbon);
            Hull(P(0,3.294f,-2.84f),1.386f,.193f,P(0,3.37f,-1.602f),1.41f,.284f,Ochre);
            Hull(P(0,3.371f,-1.565f),1.41f,.292f,P(0,3.329f,.34f),1.351f,.285f,Gold);
            Hull(P(0,3.16f,.357f),1.347f,.441f,P(0,3.087f,1.144f),1.237f,.19f,Honey);
            Box(P(0,3.619f,-.602f),1.177f,.112f,1.415f,Carbon,1.34f);
            for(int i=0;i<10;i++)
                Box(P(0,3.715f-.0034f*i,-1.213f+i*.135f),1.045f,.058f,.077f,Steel,25);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*.788f,3.629f,-.644f),.118f,.142f,2.122f,Ochre,1.38f);
                for(int i=0;i<2;i++)
                {
                    var p=P(1.419f*s,3.168f,-1.304f+i*.244f);
                    Box(p,.079f,.435f,.14f,Carbon,19);
                    Box(p+X*(.045f*s),.024f,.375f,.055f,Porcelain,19);
                }
                Box(P(1.378f*s,3.163f,-.218f),.047f,.24f,.387f,Ochre);
                Box(P(1.409f*s,3.163f,-.218f),.031f,.166f,.302f,Carbon);
                for(int i=0;i<4;i++)
                    Box(P(1.429f*s,3.163f,-.317f+i*.069f),.028f,.111f,.031f,Steel);
            }
            Tube(P(0,3.368f,-2.245f),P(0,3.612f,-2.245f),.524f,.492f,Steel,18);
            Tube(P(0,3.611f,-2.245f),P(0,3.66f,-2.245f),.408f,.408f,Carbon,18);
            Tube(P(0,3.658f,-2.245f),P(0,3.703f,-2.245f),.351f,.332f,Alloy,18);
            Box(P(0,3.71f,-2.245f),.425f,.034f,.074f,Carbon);
        }

        // Keep the boarding corridor clear above the deck. Both directions
        // use it, including a first-person view on the way out.
        void Bay()
        {
            Box(P(0,.786f,-2.047f),2.71f,.268f,1.906f,Slate);
            Box(P(0,3.221f,-2.018f),2.48f,.146f,1.97f,Steel);
            Freight();
            Cockpit();
            for(int i=0;i<9;i++)
                Box(P(0,.924f,-1.327f-i*.192f),1.281f,.008f,.144f,Steel);
            Box(P(0,3.077f,-2.056f),.36f,.023f,1.602f,Carbon);
            Box(P(0,3.055f,-2.056f),.207f,.027f,1.416f,Lamp);
            Box(P(0,3.255f,-2.98f),1.975f,.259f,.225f,Gold);
            Box(P(0,3.255f,-3.104f),.795f,.144f,.045f,Carbon);
            for(int i=-2;i<=2;i++)
                Box(P(.135f*i,3.25f,-3.142f),.094f,.059f,.039f,Lamp);
            for(int s=-1;s<=1;s+=2)
            {
                float x=s*1.164f;
                Box(P(x,1.981f,-1.983f),.594f,2.337f,2.034f,Carbon);
                Box(P(x,2.87f,-1.946f),.62f,.621f,2.04f,Ochre);
                Box(P(x,1.067f,-3.024f),.58f,.351f,.067f,Steel);
                Box(P(x,2.784f,-3.022f),.593f,.707f,.111f,Gold);
                Box(P(x,1.904f,-3.038f),.393f,1.27f,.087f,Steel);
                Box(P(s*1.259f,2.178f,-3.093f),.173f,.518f,.034f,Black);
                Box(P(s*1.259f,2.173f,-3.12f),.091f,.418f,.025f,Ice);
                for(int i=0;i<4;i++)
                    Box(P(1.229f*s,1.448f+i*.091f,-3.092f),.222f,.05f,.046f,Black);
                Box(P(s*1.232f,2.818f,-3.09f),.277f,.439f,.067f,Black);
                Box(P(s*1.232f,2.818f,-3.129f),.208f,.295f,.028f,Red);
                Box(P(s*1.232f,2.818f,-3.147f),.207f,.048f,.019f,Steel);
                Tube(P(s*.866f,1.34f,-3.18f),P(s*1.1f,1.34f,-3.18f),.134f,.136f,Ochre);
                Box(P(s*1.03f,1.34f,-3.068f),.237f,.217f,.255f,Carbon);
                Box(P(.832f*s,2.045f,-2.047f),.075f,2.243f,1.845f,Slate);
                Box(P(.705f*s,.925f,-2.08f),.044f,.017f,1.804f,Ice);
                for(int i=0;i<5;i++)
                {
                    Box(P(.784f*s,1.994f,-1.396f-.354f*i),.063f,1.941f,.078f,Steel);
                    Box(P(.736f*s,2.432f,-1.396f-.354f*i),.03f,.266f,.049f,Gold);
                }
                Line(P(s*.702f,1.739f,-1.34f),P(s*.702f,1.739f,-2.896f),.059f,Honey);
                Box(P(.70f*s,2.02f,-1.171f),.132f,2.17f,.144f,Steel);
                Box(P(.70f*s,2.29f,-1.25f),.047f,.65f,.018f,Ice);
            }
        }

        public void Boom(int s)
        {
            float x=2.049f*s;
            // Shoulder boxes. The two fixed lift jets line up with LandingDust.
            Hull(P(1.754f*s,1.693f,-.771f),.965f,.58f,P(1.651f*s,1.644f,1.637f),.627f,.364f,Slate);
            Hull(P(x,1.766f,-.723f),.745f,.717f,P(x,1.806f,1.163f),.705f,.65f,Carbon);
            Hull(P(x,1.81f,1.142f),.701f,.627f,P(x,1.784f,1.836f),.536f,.423f,Steel);
            Hull(P(x,1.784f,1.83f),.512f,.393f,P(x,1.784f,1.907f),.43f,.322f,Ochre);
            Hull(P(x,1.784f,1.909f),.392f,.296f,P(x,1.784f,1.935f),.37f,.276f,Black);
            for(int i=-2;i<=2;i++)
                Box(P(x,1.786f+i*.092f,1.947f),.63f-.06f*Abs(i),.042f,.077f,Steel,-23);
            Box(P(x,2.072f,1.814f),.33f,.081f,.078f,Lamp);
            // Reinforced tops, elbows, external feed hoses.
            Hull(P(x,2.186f,-.705f),.756f,.346f,P(x,2.178f,1.035f),.731f,.341f,Gold);
            Box(P(x,2.525f,.164f),.714f,.073f,1.256f,Carbon);
            for(int i=0;i<8;i++)
                Box(P(x,2.583f,-.355f+i*.145f),.612f,.058f,.077f,Steel,23);
            var elbow=P(s*2.677f,1.692f,.986f);
            var aft=P(s*2.685f,1.709f,-.673f);
            Hose(aft,elbow,.283f,5);
            Tube(elbow-Z*.049f,elbow+P(-.211f*s,0,.446f),.292f,.233f,Carbon,12);
            Tube(aft-Z*.18f,aft+Z*.193f,.315f,.312f,Ochre,12);
            Line(P(2.957f*s,1.719f,-.477f),P(2.951f*s,1.719f,.989f),.068f,Gold);
            Line(P(2.951f*s,1.719f,.989f),P(2.649f*s,1.719f,1.45f),.068f,Gold);
            Box(P(2.784f*s,2.077f,.121f),.066f,.156f,.384f,Slate);
            Box(P(2.824f*s,2.077f,.121f),.036f,.059f,.245f,s<0?Red:Ice);
            var jet=FrontJet(s);
            Tube(jet+Y*.64f,jet+Y*.298f,.439f,.416f,Steel,14);
            Tube(jet+Y*.345f,jet+Y*.259f,.441f,.444f,Ochre,14);
            Tube(jet+Y*.251f,jet+Y*.038f,.387f,.459f,Carbon,14);
            Tube(jet+Y*.059f,jet+Y*.025f,.466f,.461f,Alloy,14);
            Tube(jet+Y*.021f,jet+Y*.016f,.399f,.397f,Drive,14);
            Tube(jet+Y*.013f,jet+Y*.01f,.299f,.32f,Flame,14);
            // Power distribution housing and red shock mount at the pivot.
            Hull(P(1.392f*s,2.107f,-2.91f),.222f,.762f,P(1.396f*s,2.073f,-.535f),.267f,.57f,Slate);
            Hull(P(1.397f*s,2.118f,-2.666f),.236f,.787f,P(1.403f*s,2.115f,-1.339f),.272f,.671f,Stripe);
            Box(P(1.468f*s,2.015f,-2.912f),.224f,.896f,.196f,Carbon);
            Tube(Trunnion+X*(1.565f*s),Trunnion+X*(1.971f*s),.401f,.414f,Rubber,14);
            Tube(Trunnion+X*(1.628f*s),Trunnion+X*(1.71f*s),.422f,.429f,Alloy,14);
            // The strut mounts are integrated into the broad lower hull.
            for(int i=0;i<2;i++)
            {
                var joint=Foot(s,i);
                Box(joint+Y*.975f,.465f,.461f,.941f,Carbon);
                for(int j=-1;j<=1;j+=2)
                {
                    var rod=joint+Z*(j*.165f);
                    Tube(rod+Y*.443f,rod+Y*.872f,.108f,.131f,Steel);
                    Tube(rod+Y*.452f,rod+Y*.533f,.119f,.119f,Gold);
                }
            }
        }

        // All coordinates here are relative to the common pitch axis. The
        // swivelling outboard pods face aft in cruise and down during VTOL.
        public void Nacelle(int s)
        {
            float x=PodX*s;
            Hull(P(x,0,-.741f),.599f,.602f,P(x,0,.662f),.586f,.602f,Carbon);
            Hull(P(x,0,.627f),.583f,.602f,P(x,0,.869f),.527f,.544f,Steel);
            Hull(P(x,0,.868f),.523f,.534f,P(x,0,.949f),.449f,.453f,Gold);
            Hull(P(x,0,.949f),.424f,.425f,P(x,0,.977f),.394f,.398f,Black);
            for(int i=-3;i<=3;i++)
                Box(P(x,.104f*i,.988f),.705f-Abs(i)*.089f,.036f,.065f,Steel,21);
            Hull(P(x,0,-.56f),.623f,.625f,P(x,0,.51f),.613f,.621f,Ochre);
            Hull(P(x,0,-.441f),.641f,.644f,P(x,0,.407f),.622f,.642f,Gold);
            for(int d=-1;d<=1;d+=2)
            {
                Box(P(x,.635f*d,.064f),.568f,.067f,.478f,Carbon);
                for(int i=-1;i<=1;i++)
                    Box(P(x,.674f*d,.068f+.113f*i),.411f,.031f,.058f,Steel,d*22);
            }
            var pivot=P(2.932f*s,0,0);
            Tube(pivot,pivot+X*(s*.191f),.422f,.428f,Steel,14);
            Tube(pivot+X*(s*.167f),pivot+X*(s*.251f),.329f,.31f,Stripe,14);
            Box(P(3.229f*s,0,0),.26f,1.311f,1.566f,Carbon);
            Hull(P(3.268f*s,0,-.737f),.22f,.646f,P(3.268f*s,0,.691f),.199f,.599f,Steel);
            Box(P(3.494f*s,0,-.011f),.097f,1.071f,1.293f,Gold);
            Box(P(3.55f*s,0,-.009f),.046f,.151f,1.082f,Carbon);
            for(int j=-1;j<=1;j+=2)
            {
                Box(P(3.548f*s,0,.315f*j),.063f,.717f,.183f,Carbon);
                Box(P(3.593f*s,.277f,.315f*j),.026f,.096f,.11f,Steel);
                Box(P(3.593f*s,-.277f,.315f*j),.026f,.096f,.11f,Steel);
                Line(P(3.183f*s,.606f*j,-.706f),P(3.066f*s,.414f*j,-.854f),.092f,Alloy);
                Box(P(3.303f*s,.648f*j,-.694f),.199f,.081f,.123f,s<0?Red:Ice);
            }
            // Matte petal array, graphite chamber, incandescent ceramic liner.
            void BellRing(float a,float b,float r,float w,Color32 paint)=>
                Tube(P(x,0,-a),P(x,0,-b),r,w,paint,16);
            BellRing(.684f,.775f,.579f,.573f,Alloy);
            BellRing(.768f,.934f,.521f,.419f,Steel);
            BellRing(.913f,1.267f,.413f,.529f,Carbon);
            for(int i=0;i<12;i++)
            {
                float angle=30*i;
                var dir=Quaternion.AngleAxis(angle,Z)*Y;
                Line(P(x,0,-.916f)+dir*.416f,P(x,0,-1.244f)+dir*.512f,.066f,Steel);
            }
            BellRing(1.249f,1.30f,.549f,.54f,Alloy);
            BellRing(1.3f,1.316f,.489f,.49f,Black);
            BellRing(1.32f,1.33f,.443f,.435f,Drive);
            BellRing(1.331f,1.337f,.356f,.352f,Black);
            BellRing(1.339f,1.343f,.288f,.285f,Flame);
        }

        static Vector3 Foot(int side,int row)=>P(side*(row==0?1.238f:1.034f),0,row==0?-2.157f:2.144f);

        public void Struts()
        {
            for(int s=-1;s<=1;s+=2)
            for(int i=0;i<2;i++)
            {
                var p=Foot(s,i);
                for(int j=-1;j<=1;j+=2)
                {
                    var rod=p+Z*(j*.165f);
                    Tube(rod+Y*.154f,rod+Y*.711f,.069f,.066f,Alloy,8);
                    Tube(rod+Y*.124f,rod+Y*.233f,.091f,.091f,Ochre,8);
                    Line(rod+Y*.326f,rod+P(0,.098f,j*.233f),.059f,Steel);
                    Box(p+P(0,.116f,j*.497f),.459f,.092f,.217f,Steel,-j*24);
                    Box(p+P(0,.166f,j*.514f),.282f,.038f,.151f,Gold,-j*24);
                }
                Tube(p+P(-.241f,.194f,0),p+P(.241f,.194f,0),.126f,.126f,Slate);
                Tube(p+P(-.247f,.194f,0),p+P(.247f,.194f,0),.063f,.063f,Alloy);
                Box(p+Y*.046f,.462f,.092f,.874f,Rubber);
                Box(p+Y*.104f,.381f,.054f,.816f,Steel);
            }
        }

        public void Rams(bool sliding)
        {
            for(int s=-1;s<=1;s+=2)
            {
                Vector3 p=X*(s*JackX);
                if(sliding)
                {
                    Tube(p-Y*.923f,p,.043f,.043f,Alloy,8);
                    Tube(p-Y*.127f,p,.062f,.061f,Carbon,8);
                }
                else
                {
                    Tube(p,p+Y*.924f,.076f,.076f,Slate,10);
                    Tube(p+Y*.163f,p+Y*.738f,.081f,.081f,Gold,10);
                    Tube(p+Y*.823f,p+Y*.929f,.088f,.088f,Carbon,10);
                }
            }
        }

        public void Gate()
        {
            // Gate-space +Z is the tread surface. The toe tapers to meet the
            // ground, so the outside plating never cuts through the pad.
            Box(P(0,.928f,-.062f),1.69f,1.856f,.124f,Steel);
            Box(P(0,.931f,-.134f),1.533f,1.768f,.052f,Gold);
            Box(P(0,1.952f,-.047f),1.684f,.211f,.094f,Steel);
            Box(P(0,2.104f,-.028f),1.668f,.127f,.056f,Slate);
            Box(P(0,2.198f,-.014f),1.661f,.084f,.028f,Gold);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*.729f,1.038f,.01f),.127f,2.076f,.054f,Carbon);
                Box(P(s*.729f,1.041f,.039f),.041f,2.034f,.015f,Ice);
                Box(P(s*.761f,.934f,-.157f),.112f,1.803f,.039f,Carbon);
                Tube(RamTip+X*(s*.754f),RamTip+X*(s*1.038f),.096f,.096f,Steel);
                Tube(RamTip+X*(s*1.035f),RamTip+X*(s*1.064f),.053f,.052f,Gold);
                for(int i=0;i<3;i++)
                {
                    float d=.212f+i*.259f;
                    Line(P(0,d,-.171f),P(.55f*s,d+.281f,-.171f),.111f,i==0?Stripe:Carbon);
                }
                Tube(P(s*.53f,.094f,-.158f),P(s*.866f,.094f,-.158f),.079f,.079f,Carbon);
            }
            for(int i=0;i<13;i++)
                Box(P(0,.112f+.158f*i,.007f),1.27f,.046f,.014f,Carbon);
            Box(P(0,2.111f,.008f),1.4f,.094f,.016f,Gold);
            for(int i=-4;i<=4;i++)
                Box(P(.157f*i,2.111f,.02f),.071f,.098f,.014f,Carbon,0,0,27);
            // Raised registry 07, read from astern.
            Box(P(.233f,1.38f,-.168f),.096f,.512f,.034f,Carbon);
            Box(P(.522f,1.38f,-.168f),.096f,.512f,.034f,Carbon);
            Box(P(.376f,1.124f,-.168f),.382f,.09f,.034f,Carbon);
            Box(P(.376f,1.636f,-.168f),.382f,.09f,.034f,Carbon);
            Box(P(-.197f,1.636f,-.168f),.421f,.091f,.034f,Carbon);
            Line(P(-.348f,1.604f,-.168f),P(-.105f,1.104f,-.168f),.093f,Carbon);
        }
    }

    // One blended mesh for sun contact, engine bloom and the four jets.
    readonly List<Vector3> corners=new(136);
    readonly List<Vector4> uv=new(136);
    readonly List<Color> exhaustColors=new(136);
    readonly List<int> indices=new(204);
    static readonly Color Glow=new(1f,.32f,.048f), Core=new(1f,.779f,.428f);
    void CreateGlow()
    {
        flare=new Material(Resources.Load<Shader>("FrontierCascade")) {name="Kestrel / drive bloom"};
        exhaust=new Mesh {name="Plumes and contact"};
        exhaust.MarkDynamic();
        Part(exhaust,flare);
    }

    void LateUpdate()
    {
        if(!lens) lens=Camera.main;
        if(!lens) return;
        corners.Clear();uv.Clear();exhaustColors.Clear();indices.Clear();
        var cam=lens.transform;
        Vector3 u=transform.InverseTransformDirection(cam.right),v=transform.InverseTransformDirection(cam.up);
        Vector3 eye=transform.InverseTransformPoint(cam.position);
        float height=Max(0,transform.position.y-GroundY);
        if(height<15)
        {
            Vector3 p=transform.position;
            p.y=GroundY+.048f;
            var ground=transform.InverseTransformPoint(p);
            var heading=Vector3.ProjectOnPlane(transform.forward,Y).normalized;
            var b=transform.InverseTransformDirection(heading);
            var a=transform.InverseTransformDirection(Vector3.Cross(Y,heading));
            float blur=1+height*.065f, fade=1-SmoothStep(0,1,height/15);
            GlowQuad(ground,a*(4.4f*blur),b*(6.8f*blur),Color.black,1.94f*fade,0);
            for(int s=-1;s<=1;s+=2)
            {
                var side=ground+a*(s*2.26f)-b*.69f;
                GlowQuad(side,a*(1.9f*blur),b*(5.2f*blur),Color.black,1.49f*fade,0);
                if(height<2 && throttle>0)
                    for(int i=0;i<2;i++)
                        GlowQuad(side+b*(i==0?-1.45f:1.33f),a*1.17f,b*1.17f,Glow,throttle*(.82f-.39f*height),0);
            }
        }
        if(throttle>.001f)
        {
            for(int s=-1;s<=1;s+=2)
            {
                var tilt=motors.localRotation;
                Jet(Trunnion+tilt*PodJet(s),tilt*(-Z),.439f,Lerp(4.79f,2.69f,hover),throttle);
                if(hover>.02f)Jet(FrontJet(s),-Y,.345f,2.51f,throttle*hover);
            }
        }
        exhaust.Clear();
        if(corners.Count==0)return;
        exhaust.SetVertices(corners);
        exhaust.SetUVs(0,uv);
        exhaust.SetColors(exhaustColors);
        exhaust.SetTriangles(indices,0,true);

        void Jet(Vector3 p,Vector3 axis,float r,float length,float pressure)
        {
            float pulse=.93f+.07f*Sin(46*Time.unscaledTime+p.z*11+p.x);
            var dir=Vector3.Cross(axis,eye-p).normalized;
            if(dir.sqrMagnitude<.1f)dir=u;
            Vector3 reach=axis*(length*pressure*pulse);
            GlowQuad(p,u*(r*2.1f),v*(r*2.1f),Glow,pressure*.94f,0);
            GlowQuad(p+reach*.41f,reach*.57f,dir*(r*1.55f),Glow,pressure*.89f,1);
            GlowQuad(p+reach*.24f,reach*.36f,dir*(r*.69f),Core,pressure*1.25f,1);
            if(axis.z<-.6f) GlowQuad(p,u*(r*2.75f),v*(r*.108f),Glow,pressure,1);
        }
    }

    void GlowQuad(Vector3 p,Vector3 x,Vector3 y,Color tint,float opacity,float mode)
    {
        int n=corners.Count;
        corners.Add(p-x-y);corners.Add(p+x-y);corners.Add(p+x+y);corners.Add(p-x+y);
        uv.Add(new Vector4(-1,-1,mode,0));uv.Add(new Vector4(1,-1,mode,0));
        uv.Add(new Vector4(1,1,mode,0));uv.Add(new Vector4(-1,1,mode,0));
        tint.a=opacity;
        for(int i=0;i<4;i++) exhaustColors.Add(tint);
        indices.Add(n);indices.Add(n+1);indices.Add(n+2);
        indices.Add(n);indices.Add(n+2);indices.Add(n+3);
    }
}
}

