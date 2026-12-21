namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// The inhabitants share a rig convention and a single material with the field
// equipment. All authored geometry, including the moving props, is baked once.
public sealed partial class FieldProp
{
    Transform visitor;
    MeshRenderer portraitActor;
    static float CastScale(int n)=>n switch{4=>.94f,5=>1,6=>1.085f,7=>.98f,8=>1.035f,9=>.91f,11=>.97f,12=>1.016f,13=>1.062f,15=>1.04f,16=>1.01f,_=>1.14f};
    static float Width(int n)=>n switch{4=>.235f,5=>.271f,6=>.32f,7=>.305f,8=>.245f,9=>.22f,11=>.249f,12=>.232f,13=>.296f,15=>.288f,16=>.306f,_=>.277f};
    static Vector3 Arm(int n,int s)=>P(s*Width(n),1.425f,0);

    public void FaceVisitor(Transform player)=>visitor=player;

    void FacePlayer()
    {
        if(visitor && Time.deltaTime>0){
            var dir=transform.position-visitor.position;
            dir.y=0;
            if(dir.sqrMagnitude>.001f && dir.sqrMagnitude<15*15)
                rig.rotation=Quaternion.RotateTowards(rig.rotation,Quaternion.LookRotation(dir),Time.deltaTime*137);
        }
        if(role==10)rig.localPosition=Y*(.039f*Sin(Time.time*1.72f));
    }

    internal bool TryPortrait(out Transform actor)
    {
        actor=null;
        if(!rig || !batch)return false;
        actor=Instantiate(rig);
        actor.gameObject.layer=2;
        portraitActor=actor.GetComponent<MeshRenderer>();
        portraitActor.enabled=true;
        portraitActor.shadowCastingMode=ShadowCastingMode.Off;
        PortraitPose(Time.unscaledTime);
        return true;
    }

    internal void PortraitPose(float t)
    {
        if(!portraitActor)return;
        Gesture(t,0,false,true,out var a,out var b,out var c);
        block.SetMatrix(First,a); block.SetMatrix(Second,b); block.SetMatrix(Third,c);
        portraitActor.SetPropertyBlock(block);
    }

    void Gesture(float t,float age,bool ended,bool talking,out Matrix4x4 right,out Matrix4x4 left,out Matrix4x4 head)
    {
        float thank=ended?S(0,.35f,age)*(1-S(1.48f,2.1f,age)):0;
        float rhythm=Sin(t*(1.55f+role*.066f)),scan=Sin(t*1.14f);
        float act=talking ? .5f+.5f*rhythm : Pow(Max(0,Sin(t*1.3f)),3);
        float elbow=2*rhythm, pitch=1.5f*scan, other=0, roll=0;
        float turn=talking ? -6+4*scan : 17*scan, nod=2.8f*rhythm;
        switch(role){
            case 4: // Raise the radio to the ear.
                elbow=-13*act; pitch=-16*act; turn+=9*act;roll=-6*act;break;
            case 5: // Consult the wrist scanner.
                pitch=15*act;elbow=7*act;nod-=17*act;turn-=17*act;break;
            case 6: // Shield the face against the wind.
                pitch=29*act;other=-12*act;nod-=7*act;turn+=13*act;break;
            case 7: // Beckon towards the furnace.
                elbow=38*act; pitch=12*act; roll=4*act;break;
            case 8: // Check the mechanical claw.
                other=26*act;nod-=16*act;turn+=14*act;break;
            case 9: // Lift the specimen to the light.
                pitch=26*act;elbow=7*act;turn-=11*act;nod-=11*(1-act);break;
            case 11: // Show the spanner, then point to the work site.
                pitch=17*act;elbow=9*act;other=-12*act;turn-=18*act;roll=5*rhythm;break;
            case 12: // Check the triage slate and signal to the evacuation crew.
                pitch=10*act;elbow=7*act;nod-=14*act;other=-19*(1-act);turn-=12*act;break;
            case 16: // Check the crate scanner, then point to the loading bay.
                pitch=13*act;elbow=7*act;nod-=16*act;turn-=12*act;other=31*(1-act);break;
            case 15: // Check the pulse monitor and wave in the rescue team.
                pitch=15*act;elbow=9*act;nod-=12*act;turn-=9*act;other=44*(1-act);break;
            case 14: // Signal the train with the wrist receiver.
                pitch=32*act;elbow=12*act;nod-=7*act;turn+=13*act;other=24*(1-act);break;
            case 13: // Sight along the pyrometer and signal a stop with the free arm.
                pitch=24*act;elbow=9*act;nod-=9*act;turn-=15*act;other=38*(1-act);break;
            case 10: // Two counter-rotating gyroscopes.
                right=Spin(P(.40f,1.30f,0),t*70,Z);
                left=Spin(P(-.40f,1.30f,0),-t*90,X);
                head=Spin(Y*1.56f,t*30,Y)*Matrix4x4.Translate(Y*(.04f*rhythm));
                return;
        }
        // Thank-you movement is authored in scaled time, only the portrait
        // changes its pose while the conversation has frozen the world.
        right=Spin(Arm(role,1),pitch+9*thank,X)*Spin(Arm(role,1),elbow+9*thank,Z);
        left=Spin(Arm(role,-1),other+2*scan,X)*Spin(Arm(role,-1),-3-1.6f*rhythm-15*thank,Z);
        var neck=P(0,1.55f,0);
        head=Spin(neck,turn,Y)*Spin(neck,nod-14*thank,X)*Spin(neck,roll,Z);
    }

    sealed partial class Builder
    {
        static readonly Color32
            Blue=new(33,92,139,255),Coat=new(223,231,234,255),Sage=new(50,121,94,255),
            Wine=new(156,38,47,255),Ochre=new(218,142,36,255),Canvas=new(116,76,53,255),
            Purple=new(93,56,138,255),Black=new(29,22,29,255),Grey=new(185,185,173,255),
            Quartz=new(33,41,71,227),Gilt=new(237,181,96,227),Rose=new(255,77,145,90);

        // Tapered elliptic sections with smooth normals across cloth and skin.
        void Form(Color32 color,int segments,params (float y,float width,float depth,float z)[] rows)
        {
            for(int j=0;j<rows.Length;j++){
                var r=rows[j];var next=rows[Min(j+1,rows.Length-1)];var prev=rows[Max(j-1,0)];
                int start=pos.Count;
                for(int i=0;i<segments;i++){
                    float a=2*PI*i/segments,x=Sin(a),z=Cos(a);
                    Vector3 tangent=P(x*(next.width-prev.width),next.y-prev.y,z*(next.depth-prev.depth)+next.z-prev.z);
                    Vector3 normal=Vector3.Cross(P(z*r.width,0,-x*r.depth),tangent).normalized;
                    V(P(x*r.width,r.y,z*r.depth+r.z),normal,color);
                    if(j==0)continue;
                    int l=start+i,b=start+(i+1)%segments;
                    indices.Add(l-segments);indices.Add(b-segments);indices.Add(b);
                    indices.Add(b);indices.Add(l);indices.Add(l-segments);
                }
            }
        }

        void Survivor(int n)
        {
            if(n==10){Navigator();return;}
            var skin=n switch {
                4=>new Color32(169,97,62,255),5=>new Color32(117,67,48,255),6=>new Color32(209,143,109,255),
                7=>new Color32(188,119,78,255),8=>new Color32(224,150,108,255),11=>new Color32(178,108,71,255),13=>new Color32(144,83,56,255),15=>new Color32(187,116,82,255),_=>new Color32(240,181,138,255)
            };
            Color32 coat=n switch{4=>Blue,5=>Sage,6=>Coat,7=>Canvas,8=>Ochre,11 or 16=>Wine,13=>Ink,14=>Blue,15=>Ink,_=>Coat};
            Color32 trim=n switch{4=>Red,5=>Bone,6=>Blue,7=>Ochre,8=>Ink,11=>Yellow,12=>Sage,13=>Orange,14 or 16=>Ice,15=>Orange,_=>Purple};
            float w=Width(n);
            float heft=n==6||n==7||n==15 ? 1.14f:n==4||n==9?.9f:1;
            float leg=.114f*heft,stance=n switch{4=>.141f,5=>.17f,6=>.227f,7=>.21f,8=>.165f,11=>.181f,13=>.193f,15=>.177f,16=>.195f,_=>.135f};
            for(int s=-1;s<=1;s+=2){
                float x=s*stance,z=s*(n==8?-.077f:.044f);
                var heel=P(x,.196f,z);var knee=P(x,.55f,z*.73f-.05f);var hip=P(s*leg,.929f,0);
                Pod(P(x,.062f,z-.058f),.202f*heft,.106f,.353f,Ink);
                Pod(P(x,.128f,z-.057f),.199f*heft,.122f,.325f,n==6?Steel:Rubber,.92f);
                Tube(heel-Y*.04f,knee,leg*.61f,n==6?Coat:n==7?Canvas:Rubber,leg*.86f);
                Tube(knee,hip,leg*.89f,n==6?Coat:n==4?Blue:n==7?Canvas:Ink,leg*1.17f);
                Ball(knee,leg*1.96f,.205f,leg*1.93f,Rubber);
                Pod(knee-Z*.071f,leg*1.47f,.171f,.09f,n==7?Brass:n==6?Blue:Steel,.84f);
                Tube(heel-Y*.035f,heel+Y*(n==7?.196f:.096f),leg*.9f,n==7?Ink:Rubber,leg*.82f);
                Tube(heel+Y*.093f,heel+Y*.123f,leg*.91f,n==7?Hazard:trim);
                if(n!=9){
                    Pod(P(s*(leg*2),.777f,z*.55f),.096f,.198f,.171f,Ink);
                    Box(P(s*(leg*2.08f),.829f,z*.55f),.102f,.063f,.175f,trim);
                }
            }
            float d=.159f*heft;
            Form(coat,16,(.872f,0,0,0),(.88f,w*.90f,d,0),(1.025f,w*.79f,d*.86f,0),
                (1.14f,w*.79f,d*.88f,0),(1.36f,w*1.025f,d*1.08f,-.016f),(1.448f,w,d*.99f,0),
                (1.516f,.127f,.108f,.012f),(1.52f,0,0,0));
            Tube(Y*1.449f,Y*1.68f,.092f,skin,.074f,12);
            Form(Ink,16,(.954f,w*.947f,d*1.05f,0),(1.039f,w*.91f,d,0));
            Box(P(0,1,-d),.12f,.068f,.047f,Steel);
            Box(P(0,1,-d-.024f),.064f,.028f,.011f,Light);
            for(int s=-1;s<=1;s+=2){
                Box(P(s*w*.48f,1.299f,-d),.05f,.422f,.044f,n==9?Purple:Ink,-s*12, -8);
                Pod(P(s*w*.58f,1.379f,-d-.028f),.063f,.071f,.04f,Steel);
                Box(P(s*w*.68f,1.009f,-d*.82f),.133f,.133f,.098f,n==5?Bone:Rubber);
                Box(P(s*w*.68f,1.037f,-d*.82f-.051f),.119f,.024f,.024f,trim);
            }
            Kit(n,w,d);
            for(int s=-1;s<=1;s+=2){
                group=s==1?1:2;
                var shoulder=Arm(n,s);
                var elbow=P(s*(w+.088f),1.158f,s==1?-.038f:.009f);
                var hand=s<0?P(-w-.055f,.919f,-.173f):n switch{
                    4=>P(.294f,1.468f,-.235f),5=>P(.131f,1.227f,-.307f),6=>P(.315f,1.333f,-.315f),
                    7=>P(.462f,1.293f,-.311f),8=>P(.214f,1.018f,-.269f),11=>P(.34f,1.153f,-.303f),12=>P(.194f,1.17f,-.325f),
                    13=>P(.322f,1.206f,-.327f),15=>P(.29f,1.195f,-.351f),16=>P(.265f,1.195f,-.36f),_=>P(.215f,1.198f,-.293f)
                };
                if(n==8 && s<0){Prosthetic(shoulder,elbow,hand);continue;}
                float r=.096f*heft;
                var sleeve=n==7?skin:coat;
                Ball(shoulder,2.25f*r,2.21f*r,2.3f*r,sleeve);
                Tube(shoulder,elbow,r,sleeve,r*.806f);
                Tube(Vector3.Lerp(shoulder,elbow,.31f),Vector3.Lerp(shoulder,elbow,.51f),r*1.018f,n==7?Rubber:trim);
                Ball(elbow,1.78f*r,1.8f*r,1.88f*r,n==7?skin:Rubber);
                var forearm=Vector3.Lerp(elbow,hand,.785f);
                Tube(elbow,forearm,r*.95f,n==7?Ochre:coat,r*.72f);
                Tube(Vector3.Lerp(elbow,hand,n==7?.24f:.60f),hand,r*.91f,n==9?Purple:n==7?Ochre:Rubber,r*.60f);
                if(n==5 && s>0){
                    var screen=(elbow+hand)*.5f+P(0,.043f,-.081f);
                    Pod(screen,.163f,.102f,.086f,Rubber);
                    Box(screen-Z*.046f,.132f,.078f,.025f,Glass);
                    for(int i=0;i<5;i++)Box(screen+P(.021f*(i-2),0,-.061f),.012f,i%2==1?.034f:.054f,.011f,Lime);
                }
                Palm(hand,n==7?Ochre:n==9?Purple:Ink,n==7?1.18f:.95f,s);
                if(s>0)Tool(n,hand);
            }
            group=3;
            FaceOf(n,skin);
        }
        void Palm(Vector3 p,Color32 glove,float f,int s)
        {
            Ball(p,.129f*f,.137f*f,.105f*f,glove,8);
            for(int i=0;i<4;i++){
                var a=p+P((i-1.5f)*.025f,-.015f,-.015f)*f;
                Tube(a,a+P(-s*.011f,-.062f+.005f*Abs(i-1),-.019f)*f,.016f*f,glove,.014f*f,6);
            }
            Tube(p-X*(s*.035f),p-P(s*.065f,.02f,.046f),.024f*f,glove,.018f*f,6);
        }

        void Kit(int n,float w,float d)
        {
            switch(n){
                case 4:
                    Pod(P(0,1.30f,.197f),.37f,.514f,.225f,Rubber);
                    for(int s=-1;s<=1;s+=2){
                        var baseRod=P(s*.134f,1.389f,.236f);
                        var tip=baseRod+P(s*.091f,.612f+s*.114f,0);
                        Tube(baseRod,tip,.015f,Ink,.009f,7);
                        Tube(baseRod,Vector3.Lerp(baseRod,tip,.35f),.03f,Steel,-1,7);
                        Ball(tip,.031f,.05f,.032f,Light,8);
                    }
                    Form(Red,14,(1.323f,.03f,.043f,-.139f),(1.485f,.21f,.199f,0),(1.56f,.154f,.159f,0),(1.608f,.107f,.12f,0));
                    Tube(P(-.159f,1.522f,.045f),P(-.50f,1.60f,.305f),.069f,Wine,.049f,7);
                    Box(P(-.477f,1.549f,.316f),.315f,.103f,.031f,Red,20,-21,23);
                    break;
                case 5:
                    Pod(P(0,1.303f,.243f),.457f,.625f,.267f,Bone);
                    Box(P(0,1.33f,.377f),.277f,.088f,.024f,Red);
                    Box(P(0,1.33f,.38f),.091f,.281f,.026f,Red);
                    Pod(P(-.161f,.947f,-.224f),.293f,.249f,.146f,Coat);
                    Box(P(-.161f,.947f,-.300f),.161f,.048f,.014f,Red);
                    Box(P(-.161f,.947f,-.304f),.048f,.169f,.017f,Red);
                    Box(P(0,1.238f,-.199f),.056f,.711f,.036f,Ink,-32);
                    for(int i=0;i<3;i++){
                        var p=P(.058f*i-.047f,1.283f,-.215f);
                        Tube(p,p+Y*.151f,.024f,Alloy,-1,7);
                        Tube(p+Y*.111f,p+Y*.133f,.027f,i==0?Red:Lime,-1,7);
                    }
                    break;
                case 6:
                    Pod(P(0,1.346f,.258f),.496f,.67f,.256f,Blue);
                    for(int s=-1;s<=1;s+=2){
                        Tube(P(.221f*s,1.033f,.294f),P(.221f*s,1.55f,.294f),.102f,Alloy);
                        Tube(P(.221f*s,1.406f,.294f),P(.221f*s,1.486f,.294f),.109f,Ice);
                        Pod(P(.198f*s,1.296f,-.194f),.148f,.221f,.121f,Blue);
                        Box(P(.198f*s,1.352f,-.254f),.136f,.031f,.027f,Ice);
                    }
                    Form(Blue,16,(1.376f,.279f,.199f,0),(1.536f,.28f,.22f,.021f),(1.557f,.149f,.161f,.022f));
                    break;
                case 7:
                    Form(new Color32(76,45,34,255),16,(.474f,.329f,.251f,-.014f),(.494f,.341f,.256f,-.014f),
                        (.991f,.302f,.222f,-.011f),(1.273f,.29f,.22f,-.028f),(1.426f,.19f,.204f,-.022f));
                    for(int s=-1;s<=1;s+=2){
                        Box(P(s*.141f,1.347f,-.225f),.052f,.31f,.031f,Canvas,-s*10,8);
                        Ball(P(s*.137f,1.377f,-.241f),.031f,.031f,.021f,Brass,8);
                    }
                    Box(P(0,.958f,-.24f),.474f,.066f,.036f,Ink);
                    Pod(P(-.121f,.844f,-.261f),.212f,.207f,.066f,Canvas);
                    for(int i=0;i<3;i++)Tube(P(-.19f+.057f*i,.901f,-.29f),P(-.19f+.057f*i,1.086f,-.289f),.019f,i==2?Red:Alloy,-1,6);
                    Box(P(0,.543f,-.269f),.372f,.052f,.029f,Hazard);
                    Pod(P(.045f,1.293f,-.239f),.137f,.062f,.018f,Brass);
                    break;
                case 8:
                    Pod(P(0,1.26f,.214f),.41f,.572f,.224f,Steel);
                    for(int s=-1;s<=1;s+=2){
                        var p=P(.205f*s,1.18f,.256f);
                        Tube(p,p+P(.212f*s,.533f,0),.089f,Ink,.043f,7);
                        Box(p+P(.213f*s,.52f,0),.122f,.372f,.064f,Hazard,-s*33);
                        Tube(p-Y*.141f,p,.118f,Steel,.102f,10);
                        Tube(p-Y*.156f,p-Y*.127f,.103f,Ice);
                    }
                    Pod(P(-.093f,1.295f,-.169f),.228f,.231f,.103f,Ink);
                    for(int i=0;i<3;i++)Box(P(-.096f,1.34f-i*.046f,-.223f),.157f,.02f,.016f,i==2?Steel:Light);
                    Drum(1.534f,.139f,.14f,Ink);
                    break;
                case 16:
                    // Reinforced vest, inventory tags and spare power cells.
                    Pod(P(0,1.277f,-.175f),.426f,.33f,.105f,Ink);
                    for(int i=-1;i<=1;i++){
                        Pod(P(.129f*i,1.221f,-.238f),.109f,.144f,.082f,Rubber);
                        Box(P(.129f*i,1.261f,-.285f),.089f,.019f,.015f,Brass);
                    }
                    for(int i=0;i<3;i++)Box(P(-.139f+.036f*i,1.371f,-.239f),.021f,.064f,.021f,Ice,-19);
                    Pod(P(0,1.251f,.236f),.423f,.426f,.199f,Rubber);
                    for(int s=-1;s<=1;s+=2){
                        Tube(P(.129f*s,1.088f,.342f),P(.129f*s,1.403f,.342f),.059f,Steel);
                        Tube(P(.129f*s,1.363f,.342f),P(.129f*s,1.388f,.342f),.061f,Ice);
                    }
                    break;
                case 15:
                    Form(Orange,16,(.8f,.315f,.216f,0),(.906f,.31f,.216f,0),(.972f,.256f,.18f,0));
                    Form(Coat,16,(.837f,.322f,.222f,0),(.881f,.319f,.222f,0));
                    Drum(1.515f,.113f,.185f,Orange);
                    Pod(P(0,1.298f,-.208f),.229f,.237f,.067f,Orange);
                    Box(P(0,1.298f,-.248f),.143f,.053f,.015f,Coat);
                    Box(P(0,1.298f,-.248f),.053f,.143f,.015f,Coat);
                    Pod(P(0,1.282f,.276f),.427f,.498f,.224f,Orange);
                    for(int s=-1;s<=1;s+=2){
                        Box(P(s*.115f,1.282f,.398f),.043f,.454f,.028f,Coat);
                        Tube(P(s*.232f,1.15f,.263f),P(s*.232f,1.462f,.263f),.057f,Steel);
                    }
                    break;
                case 14:
                    Pod(P(0,1.278f,.197f),.399f,.422f,.125f,Ink);
                    for(int i=0;i<5;i++) Box(P(.059f*i-.118f,1.28f,.267f),.039f,.15f-.018f*i,.014f,i<3?Ice:Purple);
                    Box(P(0,1.311f,-.21f),.273f,.162f,.035f,Ink);
                    Box(P(0,1.336f,-.233f),.216f,.032f,.012f,Ice);
                    break;
                case 13:
                    // Reflective apron, induction power pack and insulated leads.
                    Form(Alloy,16,(.724f,.302f,.212f,0),(.807f,.296f,.212f,0),(1.044f,.257f,.182f,0));
                    Form(Orange,16,(.748f,.307f,.218f,0),(.785f,.305f,.218f,0));
                    Pod(P(0,1.223f,-.19f),.377f,.461f,.065f,Alloy);
                    Box(P(0,1.25f,-.227f),.136f,.136f,.016f,Ink,45);
                    for(int i=-1;i<=1;i++)Box(P(.033f*i,1.25f,-.239f),.016f,.085f,.013f,Orange,-19);
                    Pod(P(0,1.272f,.218f),.438f,.471f,.18f,Steel);
                    for(int i=-2;i<=2;i++)
                        Box(P(0,1.264f+i*.067f,.314f),.303f,.03f,.027f,Brass);
                    for(int s=-1;s<=1;s+=2)
                    {
                        Tube(P(.178f*s,1.428f,.245f),P(.178f*s,1.555f,.01f),.032f,Orange);
                        Tube(P(.178f*s,1.555f,.01f),P(.144f*s,1.4f,-.187f),.032f,Rubber);
                    }
                    break;
                case 12:
                    // Sterile field coat, a portable oxygen rig and a reader badge.
                    Form(Coat,16,(.68f,.288f,.197f,.018f),(.72f,.287f,.202f,.018f),(1.01f,.23f,.169f,0));
                    Form(Sage,16,(.716f,.292f,.209f,.018f),(.758f,.29f,.208f,.018f));
                    Pod(P(0,1.263f,.201f),.34f,.452f,.184f,Sage);
                    for(int i=-1;i<=1;i+=2)
                    {
                        var baseTank=P(.118f*i,1.042f,.296f);
                        Tube(baseTank,baseTank+Y*.354f,.073f,Alloy);
                        Tube(baseTank+Y*.25f,baseTank+Y*.33f,.074f,Blue);
                        Tube(baseTank+Y*.354f,baseTank+Y*.418f,.025f,Steel);
                    }
                    Box(P(-.107f,1.278f,-.202f),.129f,.162f,.035f,Sage);
                    Box(P(-.107f,1.308f,-.223f),.088f,.024f,.013f,Bone);
                    Box(P(-.107f,1.308f,-.223f),.024f,.088f,.013f,Bone);
                    Box(P(-.107f,1.226f,-.223f),.106f,.009f,.013f,Ice);
                    break;
                case 11:
                    // Spare power cells and a wire spool on the mechanic's belt.
                    Pod(P(0,1.265f,.209f),.399f,.421f,.195f,Rubber);
                    for(int i=-1;i<=1;i++){
                        var cell=P(.113f*i,1.085f,.308f);
                        Tube(cell,cell+Y*.331f,.049f,Steel);
                        Tube(cell+Y*.247f,cell+Y*.322f,.051f,Ice);
                        Tube(cell+Y*.331f,cell+Y*.354f,.024f,Brass);
                    }
                    Hoop(P(-w*.77f,.867f,-d),Z,.105f,.025f,.061f,Brass);
                    Box(P(0,1.227f,-d-.014f),.181f,.129f,.053f,Canvas);
                    Box(P(0,1.26f,-d-.046f),.16f,.028f,.012f,Yellow);
                    break;
                case 9:
                    Form(Coat,16,(.579f,.30f,.209f,.024f),(.605f,.319f,.211f,.019f),(1.082f,.197f,.138f,0));
                    Form(Purple,16,(.615f,.32f,.212f,.018f),(.649f,.315f,.211f,.018f));
                    Drum(1.516f,.105f,.186f,Purple);
                    var sample=P(-.224f,1.018f,.225f);
                    for(int i=0;i<2;i++){
                        var foot=sample+Y*(i*.596f);
                        Tube(foot,foot+Y*.089f,.164f,Quartz);
                        Tube(foot+Y*.031f,foot+Y*.05f,.169f,Lime);
                    }
                    for(int i=0;i<5;i++){
                        var p=sample+Quaternion.AngleAxis(72*i,Y)*X*.144f;
                        Tube(p,p+Y*.612f,.013f,Steel,-1,6);
                    }
                    Tube(sample+Y*.061f,sample+Y*.409f,.034f,Bone,.02f,8);
                    Ball(sample+Y*.41f,.229f,.117f,.225f,Lime);
                    for(int i=0;i<3;i++)Ball(sample+P(.046f*i-.065f,.278f+.079f*i,.082f),.051f,.048f,.049f,Lilac,8);
                    break;
            }
        }

        void Tool(int n,Vector3 hand)
        {
            if(n==4){
                var p=hand+Y*.061f-Z*.04f;
                Pod(p,.09f,.173f,.065f,Ink);
                Box(p-Z*.036f,.066f,.042f,.012f,Ice);
                Tube(p,p+Y*.234f,.011f,Ink,-1,6);
            }else if(n==6){
                var p=hand+Y*.081f;
                Tube(p-Y*.111f,p+Y*.116f,.054f,Rubber);
                Tube(p+Y*.118f,p+Y*.18f,.071f,Ice);
                Tube(p+Y*.18f,p+Y*.205f,.074f,Steel);
            }else if(n==7){
                var p=hand-Y*.048f;
                Tube(p-Y*.256f,p+Y*.167f,.038f,Rubber);
                Tube(p+Y*.11f,p+Y*.156f,.06f,Brass);
                Box(p+Y*.227f,.223f,.138f,.113f,Steel);
                Box(p+Y*.227f+X*.087f,.076f,.148f,.152f,Ink);
            }else if(n==9){
                var p=hand+Y*.038f;
                Tube(p,p+Y*.181f,.048f,Visor);
                Tube(p+Y*.168f,p+Y*.202f,.052f,Steel);
                Tube(p+Y*.021f,p+Y*.123f,.049f,Lime);
            }else if(n==16){
                var p=hand+Y*.133f;
                Tube(hand-Y*.095f,p,.031f,Rubber);
                Pod(p,.158f,.127f,.212f,Red);
                Box(p-Z*.111f,.129f,.085f,.029f,Ink);
                Box(p-Z*.128f,.101f,.017f,.015f,Ice);
                Box(p+Z*.107f,.118f,.069f,.016f,Visor);
            }else if(n==15){
                var p=hand+Y*.133f;
                Tube(hand-Y*.085f,p,.033f,Rubber);
                Pod(p,.191f,.148f,.079f,Coat);
                Box(p-Z*.042f,.161f,.12f,.018f,Ink);
                for(int i=-2;i<=2;i++)
                    Box(p+P(.026f*i,0,-.055f),.014f,i==0?.086f:Abs(i)==1?.053f:.022f,.012f,Lime);
            }else if(n==14){
                var p=hand+Y*.099f;
                Pod(p,.155f,.232f,.065f,Ink);
                Box(p-Z*.04f,.109f,.124f,.022f,Ice);
                Tube(p+Y*.077f,p+Y*.243f,.013f,Steel,-1,6);
            }else if(n==13){
                var p=hand+Y*.122f;
                Tube(hand-Y*.102f,p,.033f,Rubber);
                Pod(p,.144f,.129f,.214f,Yellow);
                Tube(p-Z*.094f,p-Z*.175f,.061f,Ink);
                Tube(p-Z*.176f,p-Z*.187f,.042f,Ice);
                Box(p+Z*.113f,.102f,.065f,.013f,Glass);
            }else if(n==12){
                var pad=hand+P(-.115f,.04f,-.046f);
                Pod(pad,.275f,.195f,.049f,Rubber);
                Box(pad-Z*.028f,.243f,.158f,.012f,Glass);
                for(int i=0;i<6;i++)Box(pad+P(.032f*i-.08f,0,-.039f),.02f,.047f+.062f*Abs(Sin(i*1.6f)),.012f,i==3?White:Lime);
            }else if(n==11){
                Tube(hand-Y*.129f,hand+Y*.157f,.023f,Alloy);
                Tube(hand-Y*.117f,hand+Y*.058f,.028f,Ink);
                Hoop(hand-Y*.146f,Z,.037f,.014f,.026f,Alloy);
                Box(hand+Y*.177f,.131f,.045f,.04f,Alloy);
                for(int s=-1;s<=1;s+=2)
                    Box(hand+P(.053f*s,.218f,0),.027f,.073f,.041f,Alloy,-7*s);
            }
        }

        void Prosthetic(Vector3 root,Vector3 e,Vector3 h)
        {
            Ball(root,.219f,.202f,.221f,Steel);
            Tube(root,e,.079f,Ink,.054f);
            Tube(root,Vector3.Lerp(root,e,.63f),.094f,Alloy,.068f);
            Ball(e,.176f,.157f,.153f,Quartz);
            Tube(e,h,.058f,Ink,.042f);
            for(int s=-1;s<=1;s+=2){
                Tube(e+X*(s*.054f),h+X*(s*.039f),.021f,Brass);
                var p=h+X*(s*.039f);
                Tube(p,p+P(.059f*s,-.067f,-.038f),.031f,Steel,.016f,6);
                Tube(p+P(.059f*s,-.067f,-.038f),p+P(.016f*s,-.113f,-.081f),.016f,Alloy,.011f,6);
            }
            Tube(h,h+P(0,-.055f,-.023f),.064f,Light);
        }
        void FaceOf(int n,Color32 skin)
        {
            bool broad=n==5||n==6||n==7||n==13;
            float w=broad?.152f:.136f;
            Form(skin,18,(1.554f,.006f,.012f,-.062f),(1.575f,w*.46f,.079f,-.063f),
                (1.622f,w*.80f,.119f,-.03f),(1.702f,w,.151f,-.006f),(1.778f,w,.157f,0),
                (1.86f,w*.926f,.149f,.011f),(1.921f,w*.614f,.119f,.018f),(1.95f,0,0,.015f));
            var lips=(Color32)Color.Lerp(skin,new Color32(104,38,39,255),.74f);
            var hair=n==6||n==7?Grey:n==8?Canvas:Black;
            var shade=(Color32)Color.Lerp(skin,new Color32(76,38,35,255),.3f);
            for(int s=-1;s<=1;s+=2){
                Ball(P(s*w,1.695f,0),.053f,.095f,.061f,skin,8);
                var e=P(s*.052f,1.737f,-.145f);
                Ball(e,.058f,.029f,.017f,shade,8);
                Ball(e-Z*.004f,.049f,.018f,.015f,Bone,8);
                Ball(e-P(s*.002f,0,.012f),.018f,.019f,.009f,n==8?Blue:Black,8);
                Ball(e+P(-.004f,.003f,-.017f),.004f,.005f,.002f,Bone,6);
                Tube(e+P(-s*.032f,.028f,-.009f),e+P(s*.025f,.034f,.009f),broad?.009f:.006f,Black,.005f,7);
                Box(e+P(0,.01f,-.009f),.054f,.005f,.006f,Black,s*4,0,-s*19);
            }
            Tube(P(0,1.75f,-.145f),P(0,1.686f,-.171f),.011f,skin,.019f,8);
            Ball(P(0,1.681f,-.167f),.052f,.028f,.033f,skin,10);
            Ball(P(0,1.639f,-.15f),.079f,.014f,.013f,lips,10);
            Ball(P(0,1.635f,-.151f),.065f,.009f,.012f,shade,10);
            if(n!=6)Ball(P(0,1.875f,.031f),w*2.15f,.188f,.349f,hair,16);
            switch(n){
                case 4:
                    for(int i=0;i<13;i++){
                        float a=i*2.39996f;
                        Ball(P(.104f*Cos(a),1.893f+.044f*Sin(a),.101f+.075f*Sin(i*3.09f)),.146f,.158f,.143f,hair,9);
                    }
                    Ball(P(-.095f,1.959f,.156f),.203f,.199f,.236f,Black);
                    for(int s=-1;s<=1;s+=2){
                        var e=P(s*.065f,1.866f,-.126f);
                        Ball(e,.151f,.099f,.08f,Brass);
                        Ball(e-Z*.021f,.121f,.079f,.081f,Glass);
                        Tube(e+X*(s*.064f),P(s*.15f,1.871f,.069f),.017f,Ink);
                        Ball(P(s*.158f,1.727f,.008f),.069f,.121f,.118f,Rubber);
                    }
                    Tube(P(.171f,1.714f,-.007f),P(.077f,1.641f,-.177f),.011f,Steel,-1,6);
                    Ball(P(.077f,1.641f,-.177f),.052f,.029f,.038f,Rubber,8);
                    break;
                case 5:
                    Form(Black,14,(1.531f,0,0,-.045f),(1.547f,.071f,.098f,-.047f),
                        (1.6f,.117f,.144f,-.017f),(1.632f,.129f,.151f,-.003f));
                    for(int s=-1;s<=1;s+=2){
                        Tube(P(.111f*s,1.604f,-.041f),P(.137f*s,1.775f,-.036f),.031f,Black,.018f,8);
                        Box(P(s*.144f,1.701f,-.027f),.023f,.061f,.032f,Steel);
                    }
                    Ball(P(-.015f,1.913f,.017f),.388f,.169f,.367f,Sage,14);
                    Pod(P(.074f,1.887f,-.144f),.092f,.086f,.041f,Bone);
                    Box(P(.074f,1.887f,-.17f),.02f,.064f,.013f,Red);
                    Box(P(.074f,1.887f,-.17f),.064f,.02f,.013f,Red);
                    break;
                case 6:
                    Ball(P(0,1.754f,.084f),.465f,.482f,.366f,Coat,16);
                    for(int i=0;i<=15;i++){
                        float a=PI*(-.225f+1.45f*i/15);
                        Ball(P(.197f*Cos(a),1.74f+.199f*Sin(a),-.021f),.132f,.139f,.175f,Bone,10);
                    }
                    Pod(P(0,1.756f,-.119f),.338f,.116f,.122f,Blue);
                    Pod(P(0,1.75f,-.158f),.312f,.095f,.062f,Visor);
                    Pod(P(0,1.634f,-.119f),.219f,.119f,.125f,Rubber,.76f);
                    for(int s=-1;s<=1;s+=2)Tube(P(s*.093f,1.645f,-.113f),P(s*.133f,1.625f,-.165f),.056f,Steel,.05f,8);
                    for(int i=-1;i<=1;i++)Box(P(0,1.638f+.021f*i,-.184f),.086f,.009f,.014f,Ice);
                    break;
                case 7:
                    Ball(P(0,1.88f,.174f),.227f,.213f,.221f,Grey,12);
                    for(int s=-1;s<=1;s+=2){
                        Ball(P(.128f*s,1.814f,.014f),.088f,.211f,.205f,Grey);
                        Tube(P(s*.175f,1.742f,.015f),P(s*.178f,1.966f,-.066f),.026f,Brass);
                        Tube(P(s*.154f,1.739f,.012f),P(s*.206f,1.743f,.013f),.057f,Rubber);
                        Tube(P(s*.067f,1.71f,-.137f),P(s*.092f,1.695f,-.107f),.003f,shade,.002f,6);
                    }
                    Box(P(0,1.968f,-.08f),.397f,.224f,.148f,Rubber,0,24);
                    Box(P(0,1.997f,-.163f),.318f,.129f,.04f,Brass,0,24);
                    Box(P(0,2.008f,-.187f),.29f,.095f,.028f,Glass,0,24);
                    break;
                case 8:
                    Ball(P(0,1.899f,.023f),.189f,.229f,.349f,Canvas);
                    for(int i=0;i<5;i++){
                        float z=i*.053f-.118f;
                        Tube(P(0,1.876f,z),P(-.024f,1.978f+.042f*Sin(i*.8f),z+.066f),.052f,Ochre,.024f,7);
                    }
                    Tube(P(-.078f,1.743f,-.085f),P(-.078f,1.743f,-.18f),.06f,Ink);
                    Tube(P(-.078f,1.743f,-.178f),P(-.078f,1.743f,-.192f),.041f,Ice);
                    Tube(P(-.087f,1.741f,-.132f),P(-.148f,1.725f,0),.017f,Steel);
                    Tube(P(-.126f,1.729f,0),P(-.184f,1.729f,0),.062f,Quartz);
                    break;
                case 16:
                    Ball(P(0,1.893f,.011f),.404f,.248f,.394f,Wine,16);
                    Pod(P(0,1.833f,-.138f),.372f,.035f,.325f,Ink);
                    Pod(P(0,1.911f,-.179f),.079f,.084f,.018f,Brass);
                    Box(P(0,1.912f,-.19f),.046f,.018f,.012f,Ice);
                    for(int s=-1;s<=1;s+=2){
                        Ball(P(.171f*s,1.735f,.003f),.084f,.175f,.145f,Rubber);
                        Tube(P(.171f*s,1.739f,.003f),P(.171f*s,1.877f,.003f),.021f,Steel);
                        Box(P(.213f*s,1.742f,.002f),.017f,.071f,.04f,Ice);
                    }
                    break;
                case 15:
                    Ball(P(0,1.786f,.085f),.465f,.565f,.472f,Orange,16);
                    Ball(P(0,1.915f,.01f),.389f,.227f,.389f,Ink,16);
                    for(int s=-1;s<=1;s+=2){
                        Ball(P(.165f*s,1.738f,-.047f),.101f,.274f,.186f,Coat);
                        Ball(P(.219f*s,1.747f,-.018f),.04f,.131f,.123f,Steel);
                        Pod(P(s*.086f,1.864f,-.157f),.185f,.109f,.082f,Steel);
                        Pod(P(s*.086f,1.864f,-.188f),.162f,.088f,.046f,Visor);
                        Box(P(s*.086f,1.884f,-.217f),.075f,.013f,.014f,Ice);
                    }
                    break;
                case 14:
                    Ball(P(0,1.89f,.026f),.392f,.242f,.405f,Blue,16);
                    Pod(P(0,1.83f,-.122f),.445f,.042f,.363f,Ink);
                    Box(P(0,1.856f,-.195f),.127f,.031f,.031f,Ice);
                    for(int s=-1;s<=1;s+=2){
                        Ball(P(.197f*s,1.746f,.006f),.096f,.208f,.171f,Ink);
                        Ball(P(.232f*s,1.746f,.006f),.034f,.133f,.117f,Ice);
                    }
                    Tube(P(.229f,1.698f,0),P(.089f,1.619f,-.203f),.013f,Steel);
                    break;
                case 13:
                    Ball(P(0,1.888f,.022f),.391f,.287f,.419f,Orange,16);
                    Pod(P(0,1.825f,-.022f),.423f,.036f,.473f,Ink);
                    Pod(P(0,1.748f,-.16f),.365f,.144f,.087f,Steel);
                    Pod(P(0,1.749f,-.207f),.327f,.108f,.026f,Quartz);
                    Box(P(0,1.776f,-.223f),.282f,.011f,.009f,Yellow);
                    for(int s=-1;s<=1;s+=2)
                    {
                        Tube(P(.137f*s,1.732f,0),P(.197f*s,1.732f,0),.087f,Rubber);
                        Tube(P(.197f*s,1.732f,0),P(.21f*s,1.732f,0),.06f,Orange);
                        Tube(P(.155f*s,1.751f,-.157f),P(.183f*s,1.751f,0),.019f,Alloy);
                    }
                    break;
                case 12:
                    Ball(P(0,1.884f,.159f),.206f,.206f,.196f,Black);
                    Pod(P(0,1.652f,-.125f),.226f,.122f,.092f,Sage);
                    for(int i=-1;i<=1;i++)
                        Box(P(0,1.66f+.029f*i,-.174f),.151f,.008f,.009f,Coat);
                    for(int i=-1;i<=1;i+=2){
                        Tube(P(.09f*i,1.667f,-.139f),P(.142f*i,1.718f,.016f),.009f,Coat,-1,6);
                        Tube(P(.121f*i,1.774f,-.113f),P(.161f*i,1.711f,.04f),.018f,Blue,-1,6);
                    }
                    Pod(P(0,1.75f,-.143f),.294f,.079f,.047f,Visor);
                    Box(P(.093f,1.75f,-.17f),.054f,.016f,.007f,Ice);
                    break;
                case 11:
                    Ball(P(0,1.731f,.115f),.26f,.353f,.207f,Black);
                    Ball(P(0,1.862f,.011f),.357f,.284f,.394f,Ochre,16);
                    Pod(P(0,1.827f,-.048f),.385f,.034f,.431f,Yellow);
                    Pod(P(0,1.91f,-.173f),.139f,.083f,.073f,Rubber);
                    Box(P(0,1.91f,-.214f),.092f,.047f,.016f,Ice);
                    for(int s=-1;s<=1;s+=2){
                        Tube(P(.139f*s,1.718f,0),P(.181f*s,1.718f,0),.061f,Ink);
                        Tube(P(.181f*s,1.718f,0),P(.194f*s,1.718f,0),.045f,Yellow);
                    }
                    break;
                case 9:
                    Ball(P(0,1.75f,.088f),.338f,.403f,.255f,Black,16);
                    for(int s=-1;s<=1;s+=2){
                        Tube(P(s*.112f,1.856f,.018f),P(s*.154f,1.597f,.011f),.064f,Black,.061f,9);
                        Ball(P(s*.119f,1.752f,-.072f),.078f,.302f,.109f,Black,10);
                    }
                    for(int i=-3;i<=3;i++)
                        Tube(P(i*.024f,1.894f,-.089f),P(i*.032f,1.804f-.004f*Abs(i),-.144f+.004f*i*i),.034f,Black,.022f,8);
                    Box(P(.156f,1.777f,-.117f),.049f,.021f,.025f,Lilac,20);
                    break;
            }
        }

        void Navigator()
        {
            // An archived pilot in a suspended, open-frame navigation shell.
            Tube(Y*.013f,Y*.103f,.291f,Quartz,.242f,14);
            Hoop(Y*.111f,Y,.239f,.029f,.017f,Rose);
            for(int i=0;i<4;i++){
                float a=i*PI*.5f;
                Vector3 side=P(Cos(a),0,Sin(a));
                Tube(Y*.254f+side*.112f,Y*1.193f+side*.22f,.012f,Quartz,.088f,6);
                Tube(Y*.873f+side*.268f,Y*1.431f+side*.246f,.013f,Gilt,.047f,6);
                Tube(Y*1.48f+side*.246f,Y*1.81f+side*.337f,.05f,Quartz,.008f,6);
            }
            Tube(Y*.376f,Y*1.09f,.016f,Rose,.075f);
            Tube(Y*.914f,Y*1.399f,.082f,Quartz,.211f,8);
            Ball(P(0,1.32f,-.18f),.168f,.182f,.118f,Rose);
            Hoop(P(0,1.32f,-.221f),Z,.107f,.025f,.049f,Gilt);
            for(int s=-1;s<=1;s+=2){
                var arm=P(.40f*s,1.30f,0);
                group=s==1?1:2;
                Hoop(arm,Z,.184f,.041f,.062f,Quartz,18);
                Hoop(arm,X,.136f,.023f,.051f,Gilt,16);
                Ball(arm,.105f,.105f,.106f,Rose);
                for(int i=0;i<3;i++)Ball(arm+Quaternion.AngleAxis(120*i,Z)*Y*.161f,.066f,.065f,.063f,Gilt,8);
            }
            group=3;
            Ball(Y*1.737f,.309f,.324f,.32f,Quartz,14);
            Hoop(Y*1.737f,Y,.168f,.019f,.029f,Rose);
            Hoop(Y*1.743f,P(.31f,.68f,-.66f).normalized,.21f,.016f,.032f,Gilt);
            Ball(P(0,1.736f,-.152f),.102f,.093f,.082f,White);
        }
    }
}
}
