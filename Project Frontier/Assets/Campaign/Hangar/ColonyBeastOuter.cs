namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Assemblies for the outer colonies. Props, armour and energy filaments
// stay on the same single-pass skin as the articulated mesh.
internal sealed partial class DuneBeastModel
{
    static readonly Color32
        IceShelf=new(142,213,228,65), Glacier=new(52,104,158,134),
        Soot=new(42,33,38,65), Basalt=new(80,48,54,134), Ember=new(255,60,8,255),
        Rust=new(174,77,32,65), RustedSteel=new(82,104,107,65), AmberLamp=new(255,198,47,255),
        Orchid=new(134,49,133,134), Inkcap=new(46,27,83,134), Phosphor=new(97,255,177,255),
        Ceramic=new(236,215,163,65), Onyx=new(32,34,51,65), Orichalcum=new(229,161,53,65), Halo=new(251,241,129,255);

    void OuterPalette(int map)
    {
        switch(map)
        {
            case 6: shellColor=Navy;relief=Glacier;signal=Ice;crest=IceShelf;break;
            case 7: shellColor=Soot;relief=Basalt;signal=Ember;crest=Copper;break;
            case 8: shellColor=Rubber;relief=RustedSteel;signal=AmberLamp;crest=Rust;break;
            case 9: shellColor=Inkcap;relief=Orchid;signal=Phosphor;crest=Violet;break;
            case 10: shellColor=Onyx;relief=Orichalcum;signal=Halo;crest=Ceramic;break;
        }
    }

    // A six-facet crystal with a flared base and a pointed termination.
    void Crystal(Vector3 start,Vector3 tip,float size,Color32 tone)
    {
        var axis=tip-start;
        var q=Quaternion.LookRotation(axis,Abs(axis.normalized.y)>.96f?Vector3.right:Vector3.up);
        var shoulder=start+axis*.68f;
        for(int i=0;i<6;i++)
        {
            var a=q*R(0,0,i*60)*Vector3.up*size;
            var b=q*R(0,0,(i+1)*60)*Vector3.up*size;
            int k=coords.Count;
            V(start+a*.59f,shellColor); V(start+b*.59f,shellColor);
            V(shoulder+b,tone); V(shoulder+a,tone);
            Span(k,k+1,k+2,k+3);
            k=coords.Count;
            V(shoulder+a,tone);V(shoulder+b,tone);V(tip,signal);
            Tri(k,k+1,k+2);
        }
    }

    void Fungus(Vector3 p,float height,float radius)
    {
        Pipe(p,p+Vector3.up*height,.19f*radius,.11f*radius,Inkcap,6);
        p+=Vector3.up*height;
        Pipe(p-Vector3.up*radius*.061f,p+Vector3.up*radius*.077f,radius*.92f,radius,Phosphor,9);
        Pipe(p+Vector3.up*radius*.077f,p+Vector3.up*radius*.487f,radius,.35f*radius,Orchid,9);
        Pearl(p+Vector3.up*radius*.438f,.389f*radius,.159f*radius,.389f*radius,Violet,0,0,0,0,7);
    }

    // Ordinary patrols retain their familiar tells but gain a local adaptation.
    void OuterDetails(int map,int kind)
    {
        // Refinish inherited plates and live filaments before adding landmarks.
        for(int i=0;i<tints.Count;i++)
        {
            var tint=tints[i];
            byte material=tint.a;
            if(material>210)tint=Color32.Lerp(tint,signal,.8f);
            else if(material>10)tint=Color32.Lerp(tint,material<100?crest:relief,.345f);
            tint.a=material;
            tints[i]=tint;
        }
        bone=kind==1?1:0;
        float y=kind==0?.176f:kind==1?.337f:.32f;
        for(int s=-1;s<=1;s+=2)
        {
            if(map==6)
            {
                bone=kind==1?0:kind==2?1:0;
                for(int i=0;i<3;i++)
                {
                    float x=kind==1?.323f:.198f;
                    var p=P(s*x,y-(kind==2?.172f:.015f)*i,kind==2?-.12f:.14f-.14f*i);
                    Crystal(p,p+P(s*(.139f+.069f*i),.372f-.071f*i,-.232f),.085f,IceShelf);
                }
            }
            else if(map==7)
            {
                bone=0;
                var a=P(s*.221f,y*.58f,-.044f);
                var b=a+P(s*.153f,.371f,-.291f);
                Pipe(a,b,.113f,.124f,Soot);
                Socket(b,b-a,.126f,Copper,Ember,8);
                for(int j=1;j<=3;j++)
                    Pipe(Vector3.Lerp(a,b,j*.22f),Vector3.Lerp(a,b,j*.22f+.055f),.127f,.126f,Ember);
            }
            else if(map==8)
            {
                bone=kind==0?(s<0?2:4):0;
                var p=P(s*.277f,y*.715f,-.094f);
                Plate(p,.33f,.277f,.426f,s<0?Rust:Steel,0,s*7,-s*19);
                Socket(p+P(.157f*s,.028f,.05f),Vector3.right*s,.118f,Steel,AmberLamp,8);
                if(s>0)
                {
                    var top=p+P(s*.149f,.647f,-.228f);
                    Pipe(p,top,.033f,.01f,Steel,6);
                    Pearl(top,.043f,.069f,.043f,AmberLamp,0,0,0,0,7);
                }
            }
            else if(map==9)
            {
                bone=0;
                for(int j=0;j<3;j++)
                    Fungus(P(s*(.177f+.068f*(j%2)),y*.45f,.085f-j*.154f),.291f+.104f*j,.092f+.034f*j);
            }
            else
            {
                bone=0;
                for(int j=0;j<3;j++)
                {
                    var q=R(0,0,s*(33+j*42));
                    var p=P(0,.077f,-.29f)+q*P(0,.537f,0);
                    Plate(p,.34f,.158f,.13f,Orichalcum,0,0,s*(33+j*42),.63f);
                    Plate(p+P(0,0,.074f),.193f,.051f,.042f,Halo,0,0,s*(33+j*42));
                }
            }
        }
    }

    void OuterBoss(int map)
    {
        bone=0;
        switch(map)
        {
            case 6: Leviathan();break;
            case 7: ForgeGiant();break;
            case 8: Salvager();break;
            case 9: Mycelium();break;
            case 10: Arbiter();break;
        }
    }

    void Leviathan()
    {
        Carapace(O,1.49f,1.07f,2.067f,Navy,0,0,0,-.179f,14);
        for(int j=0;j<5;j++)
        {
            float r=1-.093f*j;
            Pearl(P(0,.47f-.107f*j,.748f-.595f*j),1.566f*r,.667f*r,.76f,Glacier,21);
            for(int s=-1;s<=1;s+=2)
            {
                var a=P(s*1.12f*r,.331f,.794f-.586f*j);
                Crystal(a,a+P(s*.801f,.626f,-.686f),.274f,IceShelf);
            }
        }
        bone=1;
        Pearl(P(0,.04f,.254f),.922f,.559f,.968f,Glacier);
        Carapace(P(0,.356f,.263f),.993f,.464f,.878f,IceShelf,16);
        Pearl(P(0,-.294f,.657f),.776f,.186f,.624f,Navy);
        Pearl(P(0,-.376f,.725f),.554f,.142f,.5f,Ice);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=1;
            Horn(P(s*.623f,.266f,.313f),P(s*1.468f,1.127f,.441f),P(s*.938f,1.794f,-.91f),.307f,Glacier,Ice);
            for(int j=0;j<3;j++)
            {
                var eye=P(s*(.384f+.193f*j),.11f+.023f*j,1.093f-.16f*j);
                Socket(eye,P(s*.46f,.13f,1),.138f,Navy,Ice,8);
                var root=P(s*(.42f+.067f*j),-.232f,1.055f-.204f*j);
                Horn(root,root+P(s*.165f,-.451f,.089f),root+P(-s*.051f,-.771f+.12f*j,.017f),.126f,Bone,IceShelf);
            }
            bone=2+side;
            Pearl(P(0,0,.49f),.419f,.231f,.818f,Glacier,0,-s*6);
            for(int i=0;i<4;i++)
                Crystal(P(.126f*s,.06f,1.062f-.206f*i),P(.201f*s,.542f-.031f*i,1.194f-.206f*i),.099f,IceShelf);
            for(int i=0;i<2;i++)Stilt(4+side*4+2*i,.433f,false);
            bone=12+2*side;
            Carapace(P(0,0,.432f),.49f,.41f,.694f,Glacier);
            bone++;
            Pearl(P(0,0,.41f),.562f,.287f,.677f,Navy);
            for(int j=-1;j<2;j++)
            {
                var root=P(j*.301f,0,.483f);
                Crystal(root,root+P(.19f*j,.06f,.89f-.197f*Abs(j)),.191f,IceShelf);
            }
            for(int j=0;j<5;j++)
            {
                bone=16+5*side+j;
                Crystal(O,P(s*.34f,1.741f-.14f*j,-.461f),.366f,IceShelf);
                Crystal(P(.115f*s,0,0),P(s*.756f,.963f,-.43f),.184f,IceShelf);
            }
        }
    }

    void ForgeGiant()
    {
        Plate(O,2.818f,1.683f,1.875f,Soot,-7,0,0,.798f);
        Plate(P(0,-.751f,-.127f),1.997f,.867f,1.435f,Basalt);
        Plate(P(0,1.007f,.094f),1.16f,1.126f,1.191f,Soot,12);
        Plate(P(0,1.102f,.66f),1.011f,.227f,.223f,Ember,13);
        for(int i=-2;i<=2;i++)
            Plate(P(.138f*i,.802f,.691f),.081f,.289f,.119f,Copper,7);
        bone=1;
        Socket(O,Vector3.forward,.929f,Copper,Ember,18);
        for(int i=0;i<9;i++)
        {
            var q=R(0,0,40*i);
            Plate(q*P(0,.573f,.121f),.182f,.391f,.092f,Soot,0,0,40*i+36);
        }
        Pearl(P(0,0,.13f),.417f,.417f,.241f,Flare);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=2+side;
            Plate(O,.892f,1.65f,.317f,Basalt);
            for(int i=-2;i<=2;i++)
            {
                var p=P(0,.295f*i,.136f);
                Plate(p,.87f,.224f,.222f,Copper,-9,14*s,s*15);
                Plate(p+P(0,0,.091f),.688f,.049f,.089f,Ember,-9,14*s,s*15);
            }
            bone=4+3*side;
            Plate(P(0,0,.435f),.762f,.836f,1.13f,Copper,0,0,0,.697f);
            bone++;
            Plate(P(0,0,.508f),.898f,.894f,1.227f,Soot);
            for(int j=0;j<4;j++)Plate(P(0,.413f,.194f*j+.074f),.766f,.168f,.129f,j==1?Ember:Copper);
            bone++;
            Plate(P(0,0,.19f),1.072f,.589f,1.711f,Basalt,8);
            Plate(P(0,.098f,.568f),1.113f,.271f,.836f,Copper,8);
            bone=10+side;
            Pipe(O,P(0,1.591f,0),.33f,.43f,Soot,10);
            for(int i=1;i<=5;i++)
                Pipe(P(0,.25f*i,0),P(0,.25f*i+.121f,0),.459f,.458f,i%2==1?Copper:Ember,10);
            Socket(P(0,1.616f,0),Vector3.up,.466f,Steel,Ember);
            bone=12+side*2;
            Plate(P(0,0,.411f),1.057f,1.147f,1.099f,Soot,0,0,0,.78f);
            Socket(P(s*.513f,0,.109f),Vector3.right*s,.48f,Copper,Ember);
            bone++;
            Pipe(O,Vector3.forward,.557f,.652f,Basalt,10);
            for(int i=0;i<3;i++)Pipe(P(0,0,.173f*i),P(0,0,.173f*i+.112f),.699f,.7f,i==1?Ember:Copper,10);
            for(int i=-1;i<=1;i++)Plate(P(.459f*i,0,.804f),.429f,1.312f,.521f,Soot);
            for(int i=0;i<5;i++)
            {
                bone=16+side*5+i;
                Plate(P(0,.589f,0),.299f,1.262f,.351f,Soot);
                Plate(P(0,.653f,.185f),.184f,.992f,.052f,Ember);
                Plate(P(0,1.163f,0),.366f,.185f,.414f,Copper);
            }
        }
    }

    void Salvager()
    {
        Plate(O,2.966f,1.636f,2.883f,RustedSteel);
        Plate(P(.594f,1.029f,.237f),1.439f,1.071f,1.33f,Rust);
        Plate(P(.594f,1.096f,.903f),1.201f,.531f,.147f,Void);
        Plate(P(.594f,1.117f,.976f),.974f,.122f,.117f,AmberLamp);
        Pipe(P(1,.5f,-.21f),P(1.291f,2.722f,-.561f),.099f,.025f,Steel);
        Pearl(P(1.291f,2.722f,-.561f),.098f,.169f,.099f,Beam);
        for(int i=0;i<4;i++)Plate(P(-.919f,.89f+.21f*i,-.37f),1.49f,.193f,1.117f,i%2==0?Rust:Steel,0,9*i,8);
        bone=1;
        Socket(O,Vector3.forward,.833f,Steel,AmberLamp,16);
        for(int j=0;j<12;j++)
            Plate(R(0,0,j*30)*P(0,.792f,0),.22f,.33f,.301f,Rust,0,0,30*j);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=2+side;
            Plate(O,.64f,1.463f,.419f,side==0?Rust:Steel);
            for(int j=-1;j<2;j++)Plate(P(0,.34f*j,.186f),.53f,.12f,.081f,Orange,0,0,-23);
            for(int j=0;j<2;j++)
            {
                Stilt(4+side*4+2*j,.454f,true);
                Pipe(P(0,0,.672f),Vector3.forward,.288f,.352f,Rust);
            }
            bone=12+side*2;
            for(int j=-1;j<=1;j+=2)Plate(P(.173f*j,0,.497f),.178f,.474f,1.092f,Rust);
            for(int i=0;i<5;i++) Plate(P(0,.149f,i*.18f),.555f,.1f,.086f,Steel,0,i%2==0?22:-22);
            bone++;
            Pipe(O,P(0,0,.736f),.213f,.247f,Steel);
            if(side==0)
            {
                Socket(P(0,0,.682f),Vector3.forward,.711f,Rust,AmberLamp,16);
                for(int i=0;i<12;i++)
                    Plate(R(0,0,i*30)*P(0,.765f,.63f),.231f,.574f,.112f,Aluminium,0,0,i*30-34,.78f);
            }
            else for(int i=0;i<3;i++)
            {
                var q=R(0,0,i*120);
                Horn(P(0,0,.285f),q*P(0,1.217f,.771f),q*P(0,.166f,1.29f),.231f,Rust,Aluminium);
            }
            for(int j=0;j<5;j++)
            {
                bone=16+5*side+j;
                if(side==0 && j==0)
                {
                    Pipe(O,Vector3.up*1.142f,.076f,.081f,Steel);
                    Pipe(Vector3.up*.99f,Vector3.up*1.551f,.151f,.883f,Palladium,12);
                    Pipe(Vector3.up*1.55f,Vector3.up*1.971f,.083f,.076f,Rust);
                    continue;
                }
                Plate(P(0,.611f,0),.56f,1.33f,.192f,j%2==0?Rust:RustedSteel,0,0,7);
                for(int i=0;i<3;i++)Plate(P(0,.23f+i*.331f,.127f),.457f,.267f,.075f,i==0?AmberLamp:Indigo,0,0,7);
            }
        }
    }

    void Mycelium()
    {
        Carapace(O,1.269f,1.566f,1.116f,Inkcap);
        Pearl(P(0,1.098f,0),1.641f,.71f,1.43f,Orchid);
        for(int i=0;i<9;i++)
        {
            var p=R(0,40*i,0)*P(0,1.476f,.967f);
            Fungus(p,.279f+.237f*(i%3),.354f);
        }
        bone=1;
        Pearl(O,.598f,.871f,.466f,Phosphor);
        Pearl(P(0,.049f,.402f),.168f,.568f,.117f,Inkcap);
        for(int i=0;i<2;i++)
        {
            int s=i*2-1;
            bone=2+i;
            Carapace(O,.434f,1.136f,.455f,Orchid);
            for(int j=0;j<5;j++)
                Pearl(P(.12f*s,-.62f+j*.269f,.396f),.107f,.142f,.091f,Phosphor,0,0,0,0,7);
            for(int j=0;j<4;j++)
            {
                bone=4+i*4+j;
                Pipe(O,Vector3.forward,.294f,.017f,Orchid,8);
                for(int k=0;k<4;k++)
                    Pipe(P(0,0,k*.171f),P(0,0,k*.171f+.043f),.312f-k*.044f,.307f-k*.044f,k==2?Phosphor:Inkcap);
                Horn(P(0,0,.581f),P(.366f*s,0,.719f),P(.209f*s,.07f,.961f),.104f,Orchid,Phosphor);
            }
            bone=12+2*i;
            Pipe(O,Vector3.forward,.324f,.238f,Inkcap);
            for(int j=0;j<4;j++) Fungus(P(0,.131f,.222f*j),.298f,.173f);
            bone++;
            Pearl(P(0,0,.45f),.437f,.393f,.601f,Orchid);
            for(int j=-1;j<=1;j++)
                Horn(P(j*.195f,0,.471f),P(j*.518f,.512f,1.02f),P(j*.238f,-.076f,1.236f),.195f,Inkcap,Phosphor);
            for(int j=0;j<5;j++)
            {
                bone=16+5*i+j;
                Pearl(P(0,.177f,1.102f),.823f,.477f,1.623f,Orchid,8,0,0,-.262f);
                for(int k=-2;k<=2;k++)
                    Frond(O,P(k*.333f,-.174f,2.572f-.076f*Abs(k)),P(.128f,.296f,0),Inkcap,Phosphor);
                for(int k=0;k<3;k++) Fungus(P(.163f*k,.423f,1.199f+.349f*k),.093f+.113f*k,.189f);
            }
        }
    }

    void Arbiter()
    {
        Pearl(O,1.426f,1.426f,1.426f,Onyx,0,0,0,0,16);
        for(int i=0;i<8;i++)
        {
            var q=R(0,i*45,0);
            Crystal(q*P(0,1.069f,.724f),q*P(0,2.41f,1.311f),.264f,Orichalcum);
            Plate(q*P(0,-.846f,.986f),.788f,1.067f,.342f,Orichalcum,32,i*45);
        }
        bone=1;
        Socket(O,Vector3.forward,1.098f,Orichalcum,Halo,16);
        Pearl(P(0,0,.113f),.423f,.424f,.398f,Onyx);
        Plate(P(0,0,.531f),.361f,.361f,.188f,Halo,0,0,45,.4f);
        for(int i=0;i<2;i++)
        {
            bone=2+i;
            Plate(O,.941f,1.467f,.392f,Ceramic,0,0,45,.71f);
            Plate(P(0,0,.219f),.641f,1.091f,.213f,Onyx,0,0,45,.62f);
            Plate(P(0,0,.353f),.317f,.326f,.157f,Halo,0,0,45,.61f);
            bone=12+2*i;
            Plate(P(0,0,.497f),.789f,.778f,1.104f,Orichalcum,0,0,45,.461f);
            bone++;
            Plate(P(0,0,.476f),.665f,.671f,.837f,Onyx,0,0,45,1.361f);
            for(int j=0;j<4;j++)
            {
                var q=R(0,0,j*90);
                Horn(q*P(0,.29f,.387f),q*P(0,.718f,.742f),q*P(0,.213f,1.149f),.192f,Ceramic,Halo);
            }
        }
        for(int i=0;i<8;i++)
        {
            bone=4+i;
            Plate(O,1.326f,.413f,.398f,Orichalcum);
            Plate(P(0,0,.219f),1.064f,.228f,.103f,Onyx);
            for(int j=-1;j<2;j++)Plate(P(.29f*j,0,.276f),.119f,.118f,.072f,Halo,0,0,45);
        }
        for(int i=0;i<10;i++)
        {
            bone=16+i;
            Plate(O,1.576f,.676f,.451f,Onyx);
            Plate(P(0,.013f,.214f),1.478f,.568f,.193f,Orichalcum);
            Plate(P(0,.043f,.318f),.628f,.588f,.151f,Ceramic,0,0,45);
            Plate(P(0,.043f,.443f),.342f,.341f,.103f,Halo,0,0,45);
            for(int s=-1;s<=1;s+=2)
                Frond(P(s*.178f,.235f,0),P(s*.424f,1.434f,0),P(.193f,0,.213f),Orichalcum,Halo);
        }
    }
}

// 0–3 body/face/split armour, 4–11 locomotion, 12–15 forelimbs,
// 16–25 dorsal ornaments and 26–31 location-specific secondary joints.
public sealed partial class ColonyBeast
{
    // One source of truth for compatible bone layouts in the patrol remixes.
    internal static int Anatomy(int zone,int role) => zone switch
    {
        6 => role==1?4:3,
        7 => role==2?4:3,
        8 => role==2?3:4,
        9 => 5,
        10 => role==2?4:role==1?3:4,
        _ => zone
    };
    void OuterApex()
    {
        bool ice=map==6, forge=map==7, scrap=map==8, bloom=map==9, gold=map==10;
        float air=gold || bloom ? 1:0;
        float h=ice?.93f:forge?1.908f:scrap?1.002f:bloom?1.429f:1.72f;
        float wave=Sin(clock*(forge?2.16f:3.27f));
        float drum=forge?Abs(Sin(charge*PI*3))*wind:0;
        float hover=(air*.179f+.076f)*wave*(1-fall);
        float slam=Sin(PI*Clamp01(after/.341f));
        float walkCycle=Sin(step)*stride;
        var body=P((forge?.209f:.113f)*walkCycle,
            Lerp(h+hover+.167f*Abs(walkCycle)-.323f*wind-.486f*hit-.221f*slam-.161f*drum-.291f*opening-.22f*dash,
                -.324f,fall),-.301f*wind+.551f*hit-.137f*flash);
        var q=R(-4*wave-13*wind+18*hit+11*opening+58*fall,
            -7*turn+8*walkCycle+(forge?27*wind-17*hit:0),4*walkCycle-10*turn+21*fall);
        Bone(0,body,q);
        Mark(body,body-Vector3.forward*.93f,2.833f,.66f-.179f*air);
        if(ice)
        {
            var head=body+q*P(0,.15f+.31f*wind,1.158f+.36f*hit+.376f*opening);
            var tilt=q*R(4*wave-17*wind+23*hit-11*opening,5*wave,-4*wave);
            Bone(1,head,tilt);
            for(int i=0;i<2;i++)
            {
                int s=i*2-1;
                Bone(i+2,head+tilt*P(s*.373f,-.574f,.076f),
                    tilt*R(6+39*wind+52*opening-13*hit,s*(4+16*opening)));
            }
        }
        else
        {
            var core=body+q*P(0,bloom?.129f:0,(forge?.91f:bloom?.82f:1.397f)+.861f*opening);
            Bone(1,core,q*R(0,0,bloom?wave*8:spin));
            for(int i=0;i<2;i++)
            {
                int s=i*2-1;
                float shift=(gold?.723f:bloom?.431f:.535f)+opening*.783f+.093f*wind;
                var jaw=body+q*P(s*shift,0,(forge?1.099f:bloom?1.14f:1.617f));
                Bone(i+2,jaw,q*R(11*hit,s*(15+42*opening),s*(12*opening-6*wind+4*wave)));
            }
        }
        if(ice || scrap)
            Crawl(4,2,body,q,ice?2.646f:2.48f,ice?1.676f:1.938f,(1-wind)*(1-dash),dash*.18f);
        else if(forge)
        {
            for(int i=0;i<2;i++)
            {
                int n=4+i*3;
                int s=i*2-1;
                float lift=Max(0,Sin(step+i*PI))*stride*(1-fall);
                var hip=body+q*P(.692f*s,-.791f,-.061f);
                var toe=P(s*(.966f+.25f*wind),-.61f+.648f*lift,.24f*s)-walk*Cos(step+PI*i)*stride*.766f;
                var knee=Vector3.Lerp(hip,toe,.51f)+P(s*.122f,0,.472f+.276f*lift+.327f*wind);
                Link(n,hip,knee);Link(n+1,knee,toe);
                Bone(n+2,toe,R(14*lift,14*s,s*74*fall));
                Mark(toe,toe+Vector3.forward*.7f,.796f,.644f-.36f*lift);
                var vent=body+q*P(s*.752f,.516f,-.691f);
                Bone(10+i,vent,q*R(-9-16*drum,0,s*(-11-12*wind-25*opening)));
            }
        }
        else if(bloom)
        {
            for(int i=0;i<8;i++)
            {
                var radial=R(0,45*i);
                float ripple=Sin(3*clock-.76f*i);
                var hip=body+q*radial*P(0,-.418f,.772f);
                var toe=radial*P(.431f*ripple,-.897f+.326f*(1+ripple)*(1-hit),1.879f+.608f*ripple+.634f*wind-.498f*hit);
                Link(4+i,hip,toe);
                Mark(hip,toe,.347f,.325f);
            }
        }
        else
        {
            for(int i=0;i<8;i++)
            {
                var orb=q*R(5*wave,0,-clock*24+i*45);
                var centre=body+orb*P(0,1.882f+.276f*wind+.448f*opening,.652f+wind*.46f);
                Bone(4+i,centre,orb*R(-16-26*opening));
            }
        }
        for(int i=0;i<2;i++)
        {
            int s=i*2-1;
            float reach=(ice?2.26f:forge?2.49f:gold?3.18f:2.181f);
            var shoulder=body+q*P(s*1.126f,.251f,.241f);
            var elbow=body+q*P(s*(reach+.321f*wind),.227f+.676f*wind-.714f*hit+.182f*wave*s-.36f*opening,
                .966f+.456f*hit);
            var hand=P(s*(reach+.384f*wind+.253f*opening-.451f*hit),
                Lerp(-.071f+.261f*wave*s+2.617f*wind+.426f*drum+.686f*air-.811f*hit,-.676f,fall),
                2.141f-.754f*wind+1.049f*hit-.339f*opening-.789f*fall);
            Link(12+i*2,shoulder,elbow);
            Link(13+i*2,elbow,hand);
            if(scrap && i==0)joint[13].localRotation*=R(0,0,spin*2);
            Mark(shoulder,hand,.74f,.477f);
            for(int j=0;j<5;j++)
            {
                int n=16+i*5+j;
                float ripple=Sin(clock*2.914f-j*.689f+i*.41f);
                if(gold)
                {
                    var orb=R(0,0,clock*18+(n-16)*36);
                    var centre=body+orb*P(0,2.74f+.22f*wave+.33f*wind-.63f*fall,-.68f+hit*.764f);
                    Bone(n,centre,orb*R(11*wave+34*wind-41*opening+56*fall));
                    Mark(body,centre,.373f,.129f);
                }
                else if(bloom)
                {
                    var cap=R(0,clock*3.5f+(n-16)*36);
                    var stem=body+cap*P(0,1.262f,.744f);
                    Bone(n,stem,cap*R(9+4*ripple-27*wind+18*hit-22*opening+31*fall));
                    Mark(stem,stem+cap*Vector3.forward*2.073f,.614f,.192f);
                }
                else if(ice)
                {
                    var stem=body+q*P(.489f*s,.854f-.044f*j,.939f-.541f*j);
                    Bone(n,stem,q*R(-12+7*ripple-28*dash,0,-s*(14+3*j+22*wind+22*opening+47*fall)));
                }
                else
                {
                    var stem=body+q*P(s*(.913f+.158f*j),.671f-.097f*j,-.89f+.181f*j);
                    var angle=q*R(-14+6*ripple-12*wind+21*drum,12*s,-s*(7+11*j+13*wind+14*opening));
                    if(scrap && n==16)angle*=R(11,spin,-37);
                    Bone(n,stem,angle);
                }
            }
        }
    }
}
}
