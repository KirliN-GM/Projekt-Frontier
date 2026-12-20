namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

// All motion is a function of the port clock. Closing menus and rebuilding
// meshes can neither repeat a delivery nor move a truck back to its origin.
internal sealed class AresConvoys : MonoBehaviour
{
    const float Freight=12.65f, Service=10.55f, Road=.08f, Bay=14.45f;
    const float Stop=2.8f, Ramp=.8f, Bed=.69f, Height=.69f, BeamY=1.80f, Tire=.295f;
    const int Trucks=4, Fleet=3;
    static readonly Color32
        Tyre=new(26,29,34,255),Iron=new(45,53,60,255),Rim=new(131,144,148,255),
        Bone=new(227,225,199,255),Orange=new(252,119,30,255),Ochre=new(254,182,32,255),
        Blue=new(42,121,168,255),Red=new(181,55,33,255),Mint=new(81,185,158,255),
        Glass=new(39,81,105,109),Ice=new(163,246,255,41),Tail=new(255,66,34,41),
        Lamp=new(255,175,48,41),Shade=new(29,31,34,255);
    static Vector3 P(float x,float y,float z)=>new Vector3(x,y,z);

    sealed class Vehicle
    {
        internal Transform body,front,back,middle,cargo,beam,cable;
        internal void Drive(float angle,bool truck)
        {
            float radius=truck?Freight:Service;
            body.SetLocalPositionAndRotation(Arc(angle,radius,Road),Quaternion.Euler(0,angle+(truck?90:-90),0));
            // Integral numbers of revolutions keep the hubs continuous across wrap.
            float spin=angle*Round(radius/Tire)*(truck?1:-1);
            var rot=Quaternion.AngleAxis(spin,Vector3.right);
            front.localRotation=back.localRotation=rot;
            if(truck)middle.localRotation=rot;
        }
    }

    readonly Vehicle[] cars=new Vehicle[Trucks+Fleet];
    bool stores;

    internal static void Build(Transform root,Material alloy,int[] levels)
    {
        var fleet=root.gameObject.AddComponent<AresConvoys>();
        fleet.stores=levels[(int)Facility.Warehouse]>0;
        var first=fleet.cars[0]=new Vehicle();
        first.body=Cab(true,-1).Bake(root,"Hauler 01",alloy);
        for(int i=1;i<Trucks+Fleet;i++)
        {
            var v=fleet.cars[i]=new Vehicle();
            if(i<Trucks)
            {
                v.body=Instantiate(first.body,root,false);
                v.body.name="Hauler 0"+(i+1);
            }
            else v.body=Cab(false,i-Trucks).Bake(root,i==Trucks?"Medical":i==Trucks+1?"Scout":"Fuel",alloy);
        }
        // All 18 axles and all port cranes share the same few mesh buffers.
        first.front=Axle().Bake(first.body,"Axle",alloy);
        first.beam=Gantry().Bake(first.body,"Outrigger",alloy);
        first.cable=Tackle().Bake(first.body,"Hoist",alloy);
        for(int i=0;i<fleet.cars.Length;i++)
        {
            var v=fleet.cars[i];
            bool truck=i<Trucks;
            if(i>0)v.front=Instantiate(first.front,v.body,false);
            v.back=Instantiate(first.front,v.body,false);
            v.front.localPosition=P(0,Tire,truck?1.44f:.76f);
            v.back.localPosition=P(0,Tire,truck?-.81f:-.76f);
            if(!truck)continue;
            v.middle=Instantiate(first.front,v.body,false);
            v.middle.localPosition=P(0,Tire,-.11f);
            if(i>0)
            {
                v.beam=Instantiate(first.beam,v.body,false);
                v.cable=Instantiate(first.cable,v.body,false);
            }
            v.cargo=Pallet(i).Bake(v.body,"Supply container",alloy);
        }
        fleet.Update();
    }

    readonly struct Motion
    {
        internal readonly float angle,transfer;
        internal readonly bool loaded;
        // Transfer runs from 0 (secured inside truck) to 1 (cleared dock).
        internal Motion(float yaw,float unloading)
        {
            angle=yaw;
            transfer=Clamp01(unloading);
            loaded=transfer<.99f;
        }
    }

    static float Period(bool warehouse)=>warehouse?35:28;
    static float Destination(int id,bool warehouse)=>warehouse
        ? id switch {0=>360,1=>450,2=>540,_=>450}
        : id switch {0=>270,1=>360,2=>450,_=>540};

    // Linear velocity ramps join the cruise section at both ends. Dwell
    // is accounted for before spacing the four trucks a quarter cycle apart.
    static Motion Route(float clock,int id,bool warehouse)
    {
        float period=Period(warehouse);
        float t=Repeat(clock+id*.25f*period,period);
        float speed=360/(period-(warehouse?4:2)*Stop-(warehouse?3:2)*Ramp);
        if(t<Stop)return new Motion(225,1-t/Stop);
        t-=Stop;
        float start=225;
        if(warehouse)
        {
            float flight=45/speed+Ramp;
            if(t<flight)return Cruise(225,speed,t,flight,true);
            t-=flight;
            if(t<2*Stop)return new Motion(270,1-Abs(1-t/Stop));
            t-=2*Stop;
            start=270;
        }
        float end=Destination(id,warehouse);
        float duration=(end-start)/speed+Ramp;
        if(t<duration)return Cruise(start,speed,t,duration,true);
        t-=duration;
        if(t<Stop)return new Motion(end,t/Stop);
        return Cruise(end,speed,t-Stop,(585-end)/speed+Ramp,false);
    }

    static Motion Cruise(float start,float speed,float t,float span,bool freight)
    {
        float left=Max(0,span-t);
        float distance=t<Ramp?t*t/(2*Ramp):left<Ramp?span-Ramp-left*left/(2*Ramp):t-Ramp*.5f;
        return new Motion(start+distance*speed,freight?0:1);
    }

    static float Ease(float a,float b,float t)
    {
        float k=InverseLerp(a,b,t);
        return k*k*(3-2*k);
    }

    static void Handle(Vehicle car,Motion sample)
    {
        // The chain hoist lifts clear of the cradle, rolls out on two
        // telescoping rails, sets down at y=.12 and retracts. Dock lift
        // lowers the pallet below the platform before the next visit.
        float t=sample.transfer;
        float outboard=Ease(.14f,.46f,t);
        float hook=outboard-Ease(.82f,1,t);
        float high=Bed+.22f*Ease(.03f,.14f,t);
        float baseY=Lerp(high,.12f-Road,Ease(.46f,.66f,t));
        float shelf=baseY-.85f*Ease(.79f,.99f,t);
        if(car.cargo.gameObject.activeSelf!=sample.loaded)car.cargo.gameObject.SetActive(sample.loaded);
        if(sample.loaded)car.cargo.localPosition=P((Freight-Bay)*outboard,shelf,0);
        float beamLength=1.25f+(Bay-Freight)*(Ease(.01f,.34f,t)-Ease(.86f,1,t));
        car.beam.localPosition=P(.625f,BeamY,0);
        car.beam.localScale=P(beamLength,1,1);
        car.cable.localPosition=P((Freight-Bay)*hook,BeamY,0);
        car.cable.localScale=P(1,Lerp(BeamY-baseY-Height,.10f,Ease(.68f,.82f,t)),1);
    }

    void Update()
    {
        float t=AresTime.Now;
        for(int i=0;i<Trucks;i++)
        {
            var trip=Route(t,i,stores);
            cars[i].Drive(trip.angle,true);
            Handle(cars[i],trip);
        }
        for(int i=0;i<Fleet;i++)
        {
            float phase=i*120-Repeat(t,16f)*22.5f;
            cars[i+Trucks].Drive(phase+9*Sin(phase*Deg2Rad+1.6f*i),false);
        }
    }

    internal static ColonyMesh Axle()
    {
        var m=new ColonyMesh(480);
        for(int s=-1;s<=1;s+=2)
        {
            var q=Quaternion.Euler(0,0,-s*90);
            m.Drum(P(s*.458f,0,0),Tire,Tire,.25f,Tyre,12,q);
            m.Drum(P(s*.708f,0,0),.186f,.158f,.028f,Rim,10,q);
            m.Drum(P(s*.737f,0,0),.12f,.112f,.018f,Iron,8,q);
            m.Box(P(s*.758f,0,0),P(.018f,.073f,.218f),Ochre);
            for(int j=0;j<6;j++)
            {
                var a=Quaternion.AngleAxis(j*60,Vector3.right);
                m.Box(P(.585f*s,0,0)+a*P(0,.285f,0),P(.25f,.023f,.057f),Iron,a);
            }
        }
        return m;
    }

    internal static ColonyMesh Gantry()
    {
        var m=new ColonyMesh(150);
        for(int i=-1;i<=1;i+=2)
        {
            float z=i*.61f;
            m.Box(P(-.50f,0,z),P(1,.083f,.093f),Iron);
            m.Box(P(-.50f,.045f,z),P(1,.02f,.045f),Ochre);
            m.Box(P(-.98f,0,z),P(.042f,.1f,.122f),Lamp);
        }
        return m;
    }
    static ColonyMesh Tackle()
    {
        var m=new ColonyMesh(180);
        for(int i=-1;i<=1;i+=2)
        {
            m.Box(P(0,-.50f,i*.61f),P(.038f,1,.04f),Iron);
            m.Box(P(0,-.95f,i*.61f),P(.81f,.078f,.09f),Orange);
        }
        m.Box(P(0,-.96f,0),P(.09f,.068f,1.30f),Iron);
        return m;
    }
    internal static ColonyMesh Pallet(int id)
    {
        var m=new ColonyMesh(480);
        Color32 color=id switch {0=>Blue,1=>Red,2=>Mint,_=>Ochre};
        m.Box(P(0,.35f,0),P(1.13f,.61f,1.5f),color);
        m.Box(P(0,.037f,0),P(1.18f,.074f,1.53f),Iron);
        m.Box(P(0,.645f,0),P(1.129f,.047f,1.52f),Rim);
        for(int side=-1;side<=1;side+=2)
        {
            m.Box(P(0,.36f,side*.70f),P(1.18f,.66f,.075f),Bone);
            m.Box(P(side*.578f,.36f,0),P(.037f,.28f,.38f),Iron);
            m.Box(P(side*.6f,.37f,0),P(.016f,.08f,.245f),Lamp);
            m.Box(P(0,.677f,side*.36f),P(1.08f,.022f,.52f),color);
            for(int k=-1;k<=1;k+=2)
                m.Box(P(side*.578f,.35f,k*.43f),P(.058f,.58f,.064f),color);
        }
        return m;
    }

    internal static ColonyMesh Cab(bool truck,int type)
    {
        var m=new ColonyMesh(1600);
        float nose=truck?1.99f:1.26f;
        float tail=truck?-1.17f:-1.22f;
        float length=nose-tail,mid=(nose+tail)*.5f;
        var paint=truck?Orange:type==0?Bone:type==1?Blue:Ochre;
        // Thin skid shadows belong to the body, even when the wheels turn.
        m.Box(P(.058f,.013f,mid-.08f),P(1.46f,.006f,length+.035f),Shade);
        m.Box(P(0,.34f,mid),P(.99f,.29f,length-.11f),Tyre);
        m.Box(P(0,.595f,mid),P(1.36f,.177f,length-.11f),Iron);
        m.Box(P(0,.387f,nose-.082f),P(1.39f,.20f,.19f),Rim);
        m.Box(P(0,.51f,tail+.074f),P(1.41f,.254f,.16f),Iron);
        if(truck)
        {
            // Cargo rests in a low cradle with an inboard crane support.
            m.Box(P(0,.662f,0),P(1.29f,.056f,1.67f),Rim);
            for(int s=-1;s<=1;s+=2)
            {
                m.Box(P(.635f,1.211f,.61f*s),P(.109f,1.10f,.116f),Orange);
                m.Box(P(.635f,1.591f,.61f*s),P(.142f,.22f,.13f),Iron);
                m.Box(P(0,.737f,.87f*s),P(1.39f,.23f,.093f),Orange);
                m.Box(P(0,.51f,.982f*s),P(1.05f,.09f,.12f),Tyre);
            }
            m.Box(P(0,.66f,-1.021f),P(1.23f,.118f,.134f),Ochre);
        }
        float z=nose-.52f;
        float top=truck?1.43f:1.15f;
        m.Box(P(0,.804f,z),P(1.33f,.395f,1.004f),paint);
        m.Box(P(0,1.045f,z-.013f),P(1.192f,truck?.635f:.25f,.818f),Glass);
        // Slanted visor and painted pillars frame the windscreen.
        var slope=Quaternion.Euler(-22,0,0);
        m.Box(P(0,(top+.86f)*.5f,z+.365f),P(1.217f,top-.76f,.113f),Glass,slope);
        m.Box(P(0,top,z-.08f),P(1.306f,.105f,.882f),paint);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(P(s*.598f,(top+.86f)*.5f,z+.393f),P(.08f,top-.76f,.105f),paint,slope);
            m.Box(P(s*.603f,(top+.9f)*.5f,z-.411f),P(.09f,top-.80f,.133f),paint);
            m.Box(P(s*.52f,.773f,nose-.014f),P(.183f,.151f,.077f),Ice);
            m.Box(P(s*.521f,.53f,tail-.014f),P(.225f,.114f,.041f),Tail);
            m.Box(P(s*.665f,.645f,mid),P(.092f,.081f,length-.09f),paint);
            m.Box(P(s*.56f,.67f,tail+.024f),P(.121f,.079f,.088f),Lamp);
            m.Box(P(s*.636f,.825f,z-.17f),P(.081f,.062f,.41f),Iron);
            m.Box(P(s*.653f,.32f,z-.619f),P(.185f,.145f,.374f),Rim);
        }
        m.Box(P(0,.698f,nose-.011f),P(.76f,.313f,.053f),Iron);
        for(int i=-1;i<=1;i++)m.Box(P(0,.69f+i*.088f,nose+.022f),P(.64f,.026f,.024f),Rim);
        m.Box(P(0,top+.08f,z-.16f),P(.82f,.108f,.208f),Iron);
        for(int k=-1;k<=1;k+=2)
            m.Box(P(k*.286f,top+.157f,z-.16f),P(.225f,.109f,.155f),type==0?Ice:Lamp);

        if(type==0)
        {
            // The ambulance has a tall sealed compartment and an orange pulse panel.
            m.Box(P(0,1.025f,-.48f),P(1.29f,.796f,1.34f),Bone);
            m.Box(P(0,1.01f,-.48f),P(1.317f,.164f,1.369f),Orange);
            m.Box(P(0,1.419f,-.48f),P(.962f,.063f,1.042f),Red);
            m.Beam(P(-.39f,1.47f,-.48f),P(-.20f,1.47f,-.48f),.084f,.033f,Bone);
            m.Beam(P(-.20f,1.47f,-.48f),P(-.08f,1.47f,-.154f),.084f,.033f,Bone);
            m.Beam(P(-.08f,1.47f,-.154f),P(.10f,1.47f,-.806f),.084f,.033f,Bone);
            m.Beam(P(.10f,1.47f,-.806f),P(.21f,1.47f,-.48f),.084f,.033f,Bone);
            m.Beam(P(.21f,1.47f,-.48f),P(.39f,1.47f,-.48f),.084f,.033f,Bone);
        }
        else if(type==1)
        {
            m.Box(P(0,.80f,-.48f),P(1.20f,.317f,1.34f),Blue);
            m.Drum(P(0,.94f,-.38f),.43f,.322f,.29f,Iron,10);
            m.Box(P(0,1.275f,-.38f),P(.61f,.195f,.32f),Bone);
            m.Box(P(0,1.292f,-.21f),P(.45f,.104f,.044f),Ice);
            m.Pipe(P(.47f,.92f,-.952f),P(.47f,1.72f,-1.083f),.028f,Iron,6);
        }
        else if(type==2)
        {
            var axis=Quaternion.Euler(90,0,0);
            m.Drum(P(0,1.04f,-1.132f),.52f,.52f,1.26f,Rim,12,axis);
            for(int k=0;k<2;k++)m.Drum(P(0,1.04f,-1.036f+.83f*k),.553f,.553f,.166f,Ochre,12,axis);
            m.Drum(P(0,1.50f,-.48f),.19f,.17f,.123f,Iron,8);
        }
        return m;
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        static void Check(bool ok,string part)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / Convoy / "+part);
        }
        Cab(true,-1).Check("Vehicle / cargo");
        for(int i=0;i<Fleet;i++)Cab(false,i).Check("Vehicle / response");
        Axle().Check("Vehicle / axle");
        Gantry().Check("Vehicle / frame");
        Tackle().Check("Vehicle / tackle");
        for(int i=0;i<Trucks;i++)Pallet(i).Check("Vehicle / payload");
        // Conservative bounds account for tangential length on curved roads.
        Check(Sqrt(Pow(Service+.78f,2)+Pow(1.34f,2))<Freight-.78f &&
              Sqrt(Pow(Freight+.78f,2)+Pow(2.07f,2))<13.7f && Service-.78f>9.5f,"lane clearance");
        var angles=new float[Trucks];
        var prior=new float[Trucks];
        for(int mode=0;mode<2;mode++)
        {
            bool depot=mode==1;
            int visited=0;
            for(int step=0;step<=(int)Period(depot)*60;step++)
            {
                float t=step/60f;
                for(int i=0;i<Trucks;i++)
                {
                    var q=Route(t,i,depot);
                    angles[i]=q.angle;
                    if(step>0)Check(Abs(DeltaAngle(prior[i],q.angle))<.32f,"continuous velocity");
                    prior[i]=q.angle;
                    if(q.transfer>.01f && q.transfer<.99f)
                    {
                        float yaw=Repeat(q.angle,360);
                        Check(yaw==225 || yaw==270 || yaw==0 || yaw==90 || yaw==180,"dock alignment");
                        visited|=1<<RoundToInt(yaw/45);
                    }
                }
                for(int i=0;i<Trucks;i++)
                    for(int j=0;j<i;j++)
                        Check(Abs(DeltaAngle(angles[i],angles[j]))>32f,"truck gap");
            }
            Check(visited==((1<<5)|(1<<6)|1|(1<<2)|(1<<4)),"all five docks");
        }
        Debug.Log("Frontier / Convoy / OK / 4 haulers, 5 docks, 3 service vehicles, depot and field deliveries");
    }
#endif
}
}

