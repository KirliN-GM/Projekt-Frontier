namespace Frontier.Campaign
{
using UnityEngine;

// Rescue suit equipment. Both wrist sockets follow the same frame the artist
// sees in the world. The FPS pass hides only the far carrying handle.
internal sealed partial class ScoutGear
{
    [SerializeField] bool heavy, laserHousing;
    [SerializeField] MeshRenderer aurora, cyclone, rotor, rail, fist;
    [SerializeField] float angle, spin;
    static readonly Color32 Ceramic=new(232,222,193,140);
    static readonly Color32 Oxide=new(245,109,24,142);
    static readonly Color32 CeramicEdge=new(157,157,150,146);
    static readonly Color32 Gunmetal=new(54,65,75,129);
    static readonly Color32 Recess=new(18,24,30,44);
    const float Axis=-.18f;

    void SelectEmitter(bool select)
    {
        if(select==heavy) return;
        if(select && !cyclone)
        {
            var housing=new Builder();
            BuildHousing(housing);
            cyclone=Attach(housing,"CYKLON",wrist);
            var wheel=new Builder();
            BuildWheel(wheel);
            rotor=Attach(wheel,"Cyclone barrel cluster",cyclone.transform);
            var handle=new Builder();
            BuildYoke(handle);
            rail=Attach(handle,"Rescue yoke",cyclone.transform);
        }
        heavy=select;
        spin=0;
        if(aurora) aurora.gameObject.SetActive(!select);
        if(cyclone) cyclone.gameObject.SetActive(select);
        emitter=select?cyclone:aurora;
    }

    void SetCycloneView()
    {
        if(view && !fist)
        {
            var hand=new Builder();
            BuildProsthetic(hand);
            // Locate the wrist indicator in the same gauge range as the rotor.
            hand.Translate(Vector3.up*Axis);
            fist=Attach(hand,"Rescue glove",cyclone.transform);
            fist.transform.localPosition=Vector3.down*Axis;
        }
        rail.enabled=!view;
        if(fist) fist.enabled=view;
    }

    void SpinCyclone(bool dead,float aim,float dodge)
    {
        bool stow=dead || HeavyPilot.Charging || dodge>.51f;
        if(cyclone.gameObject.activeSelf==stow) cyclone.gameObject.SetActive(!stow);
        float speed=stow?0:HeavyPilot.Overdrive?3:Mathf.SmoothStep(0,1,aim);
        spin=Mathf.MoveTowards(spin,speed,Time.deltaTime*(speed>spin?23:9));
        angle=Mathf.Repeat(angle+Time.deltaTime*(laserHousing?235:740)*spin,360);
        var turn=Quaternion.AngleAxis(angle,Vector3.forward);
        // Keep the pivot on the axis. Glowing facets sit below the shader's
        // fill line in model space, switching the entire iris red together.
        var axis=new Vector3(0,Axis,0);
        rotor.transform.SetLocalPositionAndRotation(axis-turn*axis,turn);
    }

    Vector3 CycloneSpark()
    {
        // Select the uppermost light, where the direct view is unobstructed.
        float a=(Mathf.Repeat(angle+30,60)-30)*Mathf.Deg2Rad;
        return cyclone.transform.TransformPoint(-.091f*Mathf.Sin(a),Axis+.091f*Mathf.Cos(a),.789f);
    }

    void PoseCyclone(float framing,float breath,float swing,float rise,float dodge,float aim,float recoil)
    {
        // Kick is purely axial. A lower-frequency compression keeps the motion
        // readable when more than one discharge occurs in a single frame.
        float drive=.68f+.32f*Mathf.Cos(Time.time*52);
        float y=-.234f+.032f*aim+.004f*breath+.009f*swing+.012f*rise-.064f*dodge;
        var p=new Vector3(0,y*framing,.403f+.01f*swing-.045f*drive*recoil);
        cyclone.transform.SetLocalPositionAndRotation(p,Quaternion.Euler(12*dodge-.91f*swing*(1-aim),0,0));
    }

    // One closed arc, optionally a full annulus. Flat facets and broken bands
    // catch changing sunlight without additional material slots or renderers.
    static void Arc(Builder b,float x,float y,float a,float z,float inner,float outer,Color32 tint,
        float from=0,float span=360,int steps=16,bool closedBack=false)
    {
        Vector3 V(float t,float r,float d) => new Vector3(x+r*Mathf.Cos(t),y+r*Mathf.Sin(t),d);
        for(int i=0;i<steps;i++)
        {
            float l=(from+span*i/steps)*Mathf.Deg2Rad;
            float r=(from+span*(i+1)/steps)*Mathf.Deg2Rad;
            Vector3 p=V(l,inner,a),q=V(r,inner,a),s=V(l,outer,a),t=V(r,outer,a);
            Vector3 u=V(l,inner,z),v=V(r,inner,z),m=V(l,outer,z),n=V(r,outer,z);
            if(!closedBack) b.Quad(p,q,t,s,tint);
            b.Quad(u,m,n,v,tint);
            b.Quad(s,t,n,m,tint);
            if(inner>.0015f && !closedBack) b.Quad(p,u,v,q,tint);
            if(span<360)
            {
                if(i==0) b.Quad(p,s,m,u,tint);
                if(i==steps-1) b.Quad(q,v,n,t,tint);
            }
        }
    }

    static void BuildYoke(Builder b)
    {
        Vector3 p=CycloneSupportCenter;
        b.Plate(p.x,p.y,p.z,.19f,.048f,.045f,.014f,Gunmetal);
        for(int side=-1;side<=1;side+=2)
        {
            float x=p.x+side*.085f;
            b.Plate(x,-.004f,p.z,.034f,.215f,.055f,.012f,Alloy);
            b.Plate(x,.068f,p.z,.038f,.022f,.059f,.008f,Oxide);
        }
        b.Plate(p.x*.5f,-.091f,p.z,Mathf.Abs(p.x)+.214f,.044f,.078f,.011f,Ceramic);
        b.Plate(p.x-.061f,-.100f,p.z,.069f,.066f,.094f,.014f,Graphite);
        b.Plate(p.x-.061f,-.100f,p.z,.036f,.036f,.102f,.011f,Gauge);
        for(int i=0;i<3;i++)
            b.Plate(-.203f-.022f*i,-.091f,p.z,.013f,.047f,.083f,.005f,Oxide);
    }

    void BuildHousing(Builder b)
    {
        // A broad ivory ceramic saddle with a floating black centre and
        // two asymmetric angled rescue marks on each reinforcement.
        b.Loft(Gunmetal,new Ring(0,Axis,-.202f,.088f,.101f,.041f),
            new Ring(0,Axis,-.161f,.133f,.139f,.063f),
            new Ring(0,Axis,.207f,.157f,.157f,.081f),
            new Ring(0,Axis,.286f,.122f,.127f,.043f));
        b.Plate(0,0,0,.19f,.034f,.042f,.011f,Graphite);
        for(int i=-1;i<=1;i+=2)
        {
            b.Plate(.09f*i,-.028f,0,.033f,.091f,.059f,.011f,CeramicEdge);
            b.Plate(.090f*i,-.031f,0,.037f,.012f,.064f,.003f,Oxide);
            b.Loft(Ceramic,new Ring(.098f*i,Axis,-.176f,.024f,.088f,.019f),
                new Ring(.105f*i,Axis,-.12f,.048f,.124f,.043f),
                new Ring(.121f*i,Axis,.015f,.047f,.128f,.042f),
                new Ring(.128f*i,Axis,.038f,.031f,.093f,.028f));
            b.Loft(Ceramic,new Ring(.12f*i,Axis,.062f,.034f,.11f,.028f),
                new Ring(.12f*i,Axis,.101f,.052f,.129f,.047f),
                new Ring(.125f*i,Axis,.21f,.047f,.13f,.043f),
                new Ring(.115f*i,Axis,.25f,.043f,.103f,.04f));
            b.Plate(.151f*i,Axis,.126f,.057f,.177f,.047f,.026f,Oxide);
            b.Plate(.165f*i,Axis,.036f,.023f,.19f,.013f,.005f,Gauge);
            b.Plate(.158f*i,Axis,-.05f,.023f,.13f,.122f,.008f,Recess);
            for(int j=0;j<4;j++)
                b.Plate(.17f*i,Axis,-.089f+.025f*j,.013f,.093f,.012f,.006f,j==3?Oxide:Alloy);
            for(int j=0;j<3;j++)
            {
                float offset=.151f+j*.018f;
                Vector3 A(float y,float z)=>new Vector3(.173f*i,y,offset+z);
                Vector3 p=A(-.237f,0), q=A(-.19f,.018f), r=A(-.19f,.028f), s=A(-.237f,.01f);
                if(i>0) b.Quad(p,q,r,s,Oxide); else b.Quad(s,r,q,p,Oxide);
            }
        }
        if(!laserHousing)
        {
            // Right-hand feed keeps the belt clear of the support glove and sights.
            b.Plate(.222f,Axis-.084f,.064f,.148f,.181f,.226f,.017f,Graphite);
            b.Plate(.222f,Axis+.007f,.064f,.153f,.024f,.236f,.007f,Alloy);
            b.Plate(.296f,Axis-.045f,.06f,.012f,.106f,.05f,.004f,Oxide);
            for(int j=0;j<6;j++)
            {
                float x=.177f+j*.02f, y=Axis+.036f+.016f*Mathf.Sin(j*.63f);
                Arc(b,x,y,-.021f,.081f,.001f,.0095f,Gold,0,360,8,true);
                Arc(b,x,y,.048f,.061f,.009f,.011f,Gunmetal,0,360,8);
                Arc(b,x,y,.081f,.103f,.001f,.006f,Oxide,0,360,8,true);
            }
        }
        // Rear status window and light strips visible from overhead.
        Arc(b,0,Axis,-.219f,-.17f,.001f,.103f,Recess);
        Arc(b,0,Axis,-.23f,-.215f,.084f,.102f,CeramicEdge);
        Arc(b,0,Axis,-.224f,-.216f,.061f,.073f,Gauge);
        for(int j=-2;j<=2;j++)
            b.Plate(0,Axis+j*.016f,-.226f,.081f,.009f,.019f,.004f,j==0?Oxide:Alloy);
        b.Plate(0,-.038f,.152f,.149f,.034f,.203f,.012f,Ceramic);
        b.Plate(0,-.022f,.152f,.085f,.018f,.151f,.006f,Recess);
        for(int j=0;j<5;j++)
            b.Plate(0,-.013f,.105f+j*.023f,.060f,.007f,.013f,.003f,j==4?Oxide:Alloy);
        Arc(b,0,Axis,.228f,.298f,.001f,.159f,Graphite,0,360,24);
        Arc(b,0,Axis,.249f,.265f,.152f,.169f,Oxide,0,360,24);
        Arc(b,0,Axis,.279f,.301f,.138f,.165f,CeramicEdge,0,360,24);
        for(int i=0;i<4;i++)
        {
            Arc(b,0,Axis,.302f,.414f,.148f,.166f,Ceramic,11+90*i,62,5);
            Arc(b,0,Axis,.351f,.366f,.163f,.168f,Oxide,11+90*i,62,5);
        }
    }

    static void BuildWheel(Builder b)
    {
        Arc(b,0,Axis,.297f,.746f,.001f,.052f,Gunmetal);
        Arc(b,0,Axis,.724f,.755f,.001f,.042f,Recess,0,360,8);
        Arc(b,0,Axis,.749f,.759f,.016f,.038f,Oxide,0,360,8);
        for(int i=0;i<6;i++)
        {
            float a=i*Mathf.PI/3;
            float x=-.091f*Mathf.Sin(a), y=Axis+.091f*Mathf.Cos(a);
            // The six inner lights and their base meet opaque material,
            // so their backs never reach the display in any camera.
            void Ring(float lo,float hi,float min,float max,Color32 color) =>
                Arc(b,x,y,lo,hi,min,max,color,0,360,10,min<.002f);
            Ring(.296f,.748f,.001f,.041f,Gunmetal);
            Ring(.359f,.544f,.035f,.043f,Gauge);
            Ring(.391f,.475f,.041f,.045f,i==0?Oxide:Alloy);
            Ring(.586f,.713f,.031f,.044f,i==0?CeramicEdge:Graphite);
            Ring(.687f,.701f,.04f,.045f,CeramicEdge);
            Ring(.724f,.776f,.030f,.045f,Alloy);
            Ring(.744f,.779f,.026f,.036f,Recess);
            Ring(.746f,.778f,.001f,.025f,Gauge);
            Ring(.772f,.782f,.027f,.029f,Gauge);
        }
        Arc(b,0,Axis,.519f,.574f,.115f,.143f,Graphite,0,360,24);
        Arc(b,0,Axis,.551f,.565f,.14f,.147f,CeramicEdge,0,360,24);
        Arc(b,0,Axis,.703f,.733f,.102f,.136f,Recess,0,360,24);
        for(int i=0;i<6;i++)
        {
            float a=i*60;
            Arc(b,0,Axis,.508f,.557f,.14f,.15f,i==0?Oxide:Ceramic,a+4,52,4);
            Arc(b,0,Axis,.712f,.726f,.134f,.141f,i==0?Ceramic:Alloy,a+3,54,4);
            Arc(b,0,Axis,.731f,.742f,.113f,.136f,Oxide,a+21,18,2);
        }
    }

    static void BuildProsthetic(Builder b)
    {
        // One bionic hand. Keep the central sightline completely unobstructed.
        b.Loft(Graphite,new Ring(.231f,-.166f,-.323f,.091f,.081f),
            new Ring(.145f,-.069f,-.174f,.086f,.072f),
            new Ring(.083f,-.015f,-.112f,.063f,.061f),
            new Ring(.037f,.004f,-.039f,.051f,.041f));
        b.Loft(Ceramic,new Ring(.219f,-.126f,-.313f,.084f,.081f),
            new Ring(.141f,-.052f,-.173f,.078f,.081f),
            new Ring(.094f,-.013f,-.136f,.069f,.059f));
        b.Plate(.098f,-.012f,-.123f,.131f,.126f,.034f,.036f,Oxide);
        b.Plate(.072f,.002f,-.092f,.112f,.111f,.02f,.029f,Alloy);
        b.Plate(.017f,.012f,-.035f,.14f,.081f,.091f,.024f,Graphite);
        for(int i=0;i<4;i++)
        {
            float x=-.044f+i*.031f;
            b.Plate(x,.036f,.001f,.027f,.044f,.081f,.011f,CeramicEdge);
            b.Plate(x,.017f,.04f,.026f,.053f,.033f,.011f,Gunmetal);
            b.Plate(x,-.016f,.036f,.025f,.039f,.032f,.009f,Ceramic);
            b.Plate(x,.056f,-.024f,.019f,.012f,.023f,.005f,i==0?Oxide:Alloy);
        }
        b.Plate(.058f,-.022f,.003f,.038f,.043f,.067f,.014f,Alloy);
        b.Plate(.024f,-.027f,.023f,.065f,.036f,.038f,.008f,Ceramic);
        b.Dial(-.054f,.046f,.031f,.013f,Alloy,.018f);
        b.Dial(-.054f,.059f,.025f,.004f,Recess,.018f);
        b.Dial(-.054f,.063f,.018f,.003f,Gauge,.018f);
    }
}
}
