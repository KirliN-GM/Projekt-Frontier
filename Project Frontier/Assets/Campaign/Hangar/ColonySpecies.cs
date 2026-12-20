namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// A single batch per creature. Each rig shares only its joint convention,
// so a hinged wing, magnetic jaw or growing fruit can have a local animation.
internal sealed partial class DuneBeastModel
{
    void HuntForm(int map)
    {
        switch(map)
        {
            case 4: KiteDrake(); break;
            case 5: LeafMantis(); break;
            case 6: Antler(); break;
            case 7: SlagBug(); break;
            case 8: TowDrone(); break;
            case 9: Inkling(); break;
            case 10: Oracle(); break;
            default: Hunter(); break;
        }
    }

    void KiteDrake()
    {
        // Copper sails stretched across articulated dark wing ribs.
        Carapace(O,.287f,.218f,.68f,Navy);
        for(int i=0;i<3;i++)
        {
            bone=i+6;
            Pipe(O,P(0,0,-.35f),.135f-.033f*i,.091f-.033f*i,Rain);
            Frond(O,P(0,.21f,-.41f),P(.093f,0,0),Reef,Amber);
        }
        bone=1;
        Carapace(P(0,.045f,.141f),.259f,.225f,.407f,Indigo,14);
        Pearl(P(0,-.112f,.265f),.169f,.141f,.247f,Ember);
        Pearl(P(0,-.104f,.352f),.107f,.094f,.173f,Flare);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=1;
            Horn(P(.148f*s,.092f,.249f),P(.382f*s,.332f,.07f),P(.32f*s,.57f,-.26f),.097f,Navy,Copper);
            Pearl(P(.151f*s,.079f,.361f),.086f,.033f,.072f,Amber,9,s*31,s*27);
            bone=0;
            Horn(P(.11f*s,-.069f,-.16f),P(.34f*s,-.311f,-.184f),P(.27f*s,-.448f,.041f),.08f,Rain,Copper);
            for(int j=0;j<2;j++)
            {
                bone=2+side*2+j;
                float span=j==0?.69f:.925f;
                var a=P(-s*.083f,0,.185f-j*.07f);
                var b=P(s*span,0,j==0?.133f:-.42f);
                Horn(a,Vector3.Lerp(a,b,.38f)+P(0,.16f,.12f),b,.083f,Navy,Rain);
                for(int i=0;i<5;i++)
                {
                    float t=i*.207f;
                    var root=Vector3.Lerp(a,b,t);
                    var tip=root+P(s*.067f,-.44f*(1-j*t),-(.82f-.13f*j)*(1-j*t*.81f));
                    Frond(root+P(0,.041f,.058f),tip,P(.2f,0,.002f),i%2==0?Reef:Copper,Wine);
                    Pipe(root,tip,.023f,.007f,Indigo,5);
                    Pipe(root+P(.037f*s,.024f,0),tip+P(.031f*s,.009f,0),.012f,.003f,Amber,5);
                }
            }
        }
    }

    void LeafMantis()
    {
        Pearl(P(0,0,-.21f),.221f,.187f,.424f,Amberwood);
        Pipe(P(0,0,-.21f),P(0,.327f,.335f),.151f,.087f,Moss);
        for(int i=0;i<2;i++)
        {
            bone=15+i;
            Pearl(P(0,0,-.179f),.26f-i*.085f,.192f-i*.043f,.322f,i==0?Moss:Leaf);
            Frond(P(0,.136f,0),P(0,.18f,-.46f),P(.162f,0,0),Leaf,Sap);
        }
        bone=1;
        Carapace(P(0,.02f,.083f),.352f,.168f,.214f,Moss,-14);
        for(int side=0;side<2;side++)
        {
            int s=2*side-1;
            bone=1;
            Pearl(P(s*.245f,.07f,.189f),.126f,.138f,.091f,Sap);
            Pearl(P(s*.245f,.07f,.268f),.032f,.086f,.021f,Void);
            Horn(P(s*.14f,.067f,0),P(s*.31f,.456f,-.11f),P(s*.43f,.481f,.171f),.032f,Leaf,Bone);
            bone=2;
            Horn(P(.12f*s,-.013f,0),P(.223f*s,-.24f,.316f),P(.128f*s,.128f,.344f),.064f,Amberwood,Leaf);
            bone=3+side*6;
            Pipe(O,Vector3.forward,.079f,.152f,Moss,7);
            Frond(O,P(.11f*s,0,.92f),P(0,.209f,0),Leaf,Bone);
            bone++;
            Horn(O,P(.281f*s,.051f,.629f),Vector3.forward,.149f,Leaf,Bone);
            for(int j=1;j<=4;j++)
                Pipe(P(.126f*s,0,j*.16f),P(-.072f*s,0,.112f+j*.16f),.041f,.005f,Sap,5);
            for(int l=1;l<3;l++) Stilt(3+side*6+l*2,.087f,false);
            bone=17;
            for(int j=0;j<3;j++)
                Frond(O,P(s*(.376f-.064f*j),.253f+.228f*j,-.321f+j*.092f),P(.139f,.08f,.041f),Leaf,j==1?Sap:Moss);
        }
    }

    void Antler()
    {
        Pearl(O,.35f,.4f,.666f,Glacier);
        Carapace(P(0,.144f,.183f),.44f,.336f,.55f,IceShelf);
        for(int i=0;i<4;i++)
        {
            Stilt(3+2*i,.157f,false);
            Pearl(P(0,0,.871f),.139f,.12f,.164f,Navy);
            Pearl(P(0,.07f,.42f),.139f,.1f,.339f,IceShelf);
        }
        for(int i=0;i<2;i++)
        {
            bone=11+i;
            Pearl(P(0,.015f,-.213f),.13f,.176f,.29f,i==0?Navy:IceShelf);
        }
        bone=13;
        for(int i=0;i<5;i++)
            Crystal(P(0,0,.15f-i*.135f),P(0,.58f-i*.078f,-.11f-i*.135f),.123f,Glacier);
        bone=1;
        Pearl(P(0,.07f,.153f),.31f,.29f,.42f,Glacier);
        Carapace(P(0,.22f,.122f),.299f,.177f,.353f,IceShelf);
        for(int s=-1;s<=1;s+=2)
        {
            bone=1;
            var baseP=P(.177f*s,.21f,.134f);
            var ridge=P(.55f*s,.64f,-.19f);
            Horn(baseP,ridge,P(.71f*s,.92f,-.34f),.117f,Glacier,IceShelf);
            for(int i=0;i<3;i++)
            {
                var a=Vector3.Lerp(baseP,ridge,.227f+.284f*i);
                Crystal(a,a+P(.115f*s,.324f+i*.065f,.124f-i*.056f),.058f,IceShelf);
            }
            Pearl(P(.183f*s,.133f,.449f),.098f,.033f,.044f,Ice,5,s*27,18*s);
            Horn(P(.173f*s,.028f,.42f),P(.228f*s,-.201f,.573f),P(.166f*s,-.28f,.503f),.056f,Bone,Ice);
            bone=2;
            Horn(P(.12f*s,-.005f,.162f),P(.19f*s,-.036f,.473f),P(.13f*s,.181f,.578f),.096f,Glacier,Bone);
        }
    }

    void SlagBug()
    {
        Plate(O,1.116f,.738f,1.187f,Soot,-4,0,0,.81f);
        Plate(P(0,.297f,.074f),1.019f,.355f,1.08f,Copper,-9);
        for(int i=0;i<4;i++)Stilt(3+i*2,.183f,true);
        for(int i=0;i<2;i++)
        {
            bone=11+i;
            Plate(P(0,0,-.16f),.496f-.094f*i,.441f,.426f,Basalt);
            Plate(P(0,.212f,-.226f),.354f,.06f,.096f,Ember);
        }
        bone=13;
        for(int s=-1;s<=1;s+=2)
        {
            var a=P(s*.24f,0,-.22f);
            var b=a+P(s*.086f,.458f,-.147f);
            Pipe(a,b,.115f,.135f,Soot);
            Socket(b,b-a,.142f,Copper,Ember);
        }
        bone=1;
        Plate(P(0,.12f,.326f),.942f,.483f,.666f,Copper,14,0,0,.897f);
        Plate(P(0,.026f,.602f),.802f,.318f,.17f,Void);
        Plate(P(0,.032f,.67f),.671f,.21f,.052f,Ember);
        for(int i=-2;i<=2;i++)
        {
            Plate(P(.118f*i,.011f,.701f),.049f,.275f,.044f,Soot,-5);
            var tip=P(.124f*i,-.117f,.711f);
            Pipe(tip,tip+P(0,-.127f-(i%2==0?.094f:0),.058f),.037f,.022f,Amber,6);
        }
        bone=2;
        Plate(P(0,-.171f,.467f),.984f,.131f,.686f,Steel,-5);
        for(int i=-2;i<=2;i++)Plate(P(.178f*i,-.152f,.76f),.146f,.158f,.234f,Brass,-15,0,0,.6f);
    }

    void TowDrone()
    {
        Plate(O,.764f,.427f,.978f,RustedSteel,-12);
        Plate(P(0,.19f,0),.588f,.249f,.677f,Rust);
        bone=1;
        Plate(O,.804f,.288f,.386f,Void,-14);
        Plate(P(0,0,.197f),.607f,.074f,.049f,AmberLamp);
        for(int side=0;side<2;side++)
        {
            float s=side*2-1;
            bone=2+2*side;
            Plate(P(s*.336f,0,0),.776f,.246f,.34f,Steel);
            for(int i=0;i<10;i++)
            {
                float a=i*36;
                var p=P(s*.665f+.401f*Cos(a*Deg2Rad),0,.4f*Sin(a*Deg2Rad));
                Plate(p,.295f,.15f,.091f,i%3==0?Orange:RustedSteel,0,-a+90);
            }
            bone++;
            Pipe(P(0,-.11f,0),P(0,.097f,0),.131f,.089f,Rust);
            for(int i=0;i<3;i++)
                Plate(R(0,i*120,0)*P(0,0,.219f),.112f,.043f,.318f,Aluminium,-7,i*120);
            bone=6+side;
            Horn(O,P(.146f*s,-.49f,.331f),P(-.168f*s,-.326f,.68f),.094f,Rust,Steel);
        }
        bone=8;
        Pipe(O,P(0,.48f,-.57f),.042f,.013f,Steel);
        Pearl(P(0,.48f,-.57f),.06f,.061f,.063f,AmberLamp);
    }

    void Inkling()
    {
        Pearl(O,.398f,.263f,.528f,Inkcap);
        for(int i=0;i<6;i++)Stilt(3+2*i,.07f,false);
        for(int i=0;i<2;i++)
        {
            bone=15+i;
            Horn(O,P(0,.16f,-.26f),P(0,0,-.46f),.089f,Orchid,Phosphor);
        }
        bone=17;
        Fungus(P(0,-.22f,0),.319f,.659f);
        for(int i=0;i<12;i++)
        {
            var edge=R(0,i*30,0)*P(0,.121f,.55f);
            Horn(edge,edge+Vector3.down*.24f,edge*1.17f+Vector3.down*(.41f+.146f*Sin(i*3.4f)),.023f,Orchid,Phosphor);
        }
        bone=1;
        Pearl(P(0,0,.2f),.282f,.22f,.28f,Orchid);
        for(int s=-1;s<=1;s+=2)
        {
            bone=1;
            Pearl(P(.124f*s,.061f,.423f),.084f,.126f,.065f,Inkcap);
            Pearl(P(.123f*s,.055f,.461f),.049f,.089f,.042f,Violet);
            bone=2;
            Horn(P(.152f*s,0,.14f),P(.284f*s,-.291f,.492f),P(.13f*s,.181f,.578f),.072f,Inkcap,Phosphor);
        }
    }

    void Oracle()
    {
        Carapace(O,.294f,.271f,.598f,Onyx);
        bone=1;
        Socket(P(0,0,.127f),Vector3.forward,.267f,Ceramic,Halo,10);
        Pearl(P(0,0,.112f),.135f,.14f,.21f,Halo);
        for(int i=0;i<2;i++)
        {
            float s=2*i-1;
            bone=2+2*i;
            Plate(P(s*.35f,0,0),.873f,.237f,.49f,Ceramic,0,-19*s,0,.36f);
            bone++;
            for(int j=0;j<3;j++)
            {
                Plate(P(s*.096f*j,.03f,.17f-j*.221f),.221f,.12f,1.6f-j*.274f,j==1?Orichalcum:Onyx,0,12*s,0,.125f);
                Plate(P(s*.096f*j,.094f,.17f-j*.221f),.071f,.054f,1.43f-j*.274f,Halo,0,12*s,0,.08f);
            }
        }
        for(int i=0;i<3;i++)
        {
            bone=6+i;
            Pipe(O,P(0,0,-.32f),.09f,.046f,Orichalcum);
            Plate(P(0,0,-.244f),.239f,.239f,.077f,Ceramic,0,0,45);
        }
    }

    void GuardForm(int map)
    {
        if(map<=5){Sentinel();return;}
        bool living=map==6 || map==9;
        // Joints 2-7 remain heel-rigged to follow the steps. Arm silhouettes
        // change with the role, not just the colour of the torso.
        if(living)
        {
            Pearl(O,.43f,.441f,.287f,shellColor);
            Carapace(P(0,.12f,.098f),.451f,.311f,.255f,relief);
            Pearl(P(0,-.334f,-.044f),.28f,.286f,.232f,relief);
        }
        else if(map==10)
        {
            Plate(O,.674f,.741f,.29f,Onyx,0,0,45,.552f);
            Plate(P(0,0,.067f),.464f,.504f,.31f,Orichalcum,0,0,45,.611f);
            Plate(P(0,0,.168f),.171f,.167f,.24f,Halo,0,0,45);
            for(int i=-2;i<=2;i++)
            {
                var start=P(.082f*i,-.232f,-.044f);
                var end=P(.231f*i,-1.23f+.151f*Abs(i),.197f-.168f*Abs(i));
                Frond(start,end,P(.19f,0,.067f),Orichalcum,Ceramic);
                Pipe(start+P(0,0,.067f),end,.021f,.005f,Halo,5);
            }
        }
        else
        {
            Plate(O,map==7?1.038f:.836f,.63f,.597f,shellColor,-6,0,0,.79f);
            Plate(P(0,-.338f,0),.605f,.29f,.426f,Steel);
            if(map==8)
            {
                Socket(P(0,.016f,.328f),Vector3.forward,.261f,Steel,AmberLamp,8);
                for(int i=0;i<3;i++)
                    Plate(P(.325f,.131f-i*.112f,.309f),.153f,.051f,.081f,Aluminium,-3,0,-25);
            }
            else
            {
                Plate(P(0,.048f,.255f),.61f,.41f,.194f,crest,-8);
                for(int i=-2;i<=2;i++)
                    Plate(P(i*.093f,.047f,.357f),.049f,.261f,.023f,signal,-7);
            }
        }
        bone=1;
        switch(map)
        {
            case 6:
                Pearl(P(0,.121f,.091f),.297f,.292f,.25f,Navy);
                for(int s=-1;s<=1;s+=2)
                    Crystal(P(.134f*s,.17f,0),P(.525f*s,.641f,-.082f),.129f,IceShelf);
                break;
            case 7:
                Plate(P(0,.096f,0),.521f,.43f,.533f,Copper,7);
                Plate(P(0,.1f,.262f),.443f,.197f,.156f,Soot);
                break;
            case 8:
                Pipe(P(0,-.133f,0),P(0,.203f,.121f),.146f,.107f,Steel);
                Plate(P(0,.181f,.156f),.71f,.239f,.354f,Rust);
                Pipe(P(.286f,.181f,.145f),P(.31f,.647f,.181f),.038f,.007f,Aluminium);
                break;
            case 9:
                Pearl(P(0,.11f,.077f),.216f,.329f,.221f,Inkcap);
                Fungus(P(0,.081f,0),.27f,.626f);
                break;
            default:
                Plate(P(0,.173f,.065f),.452f,.446f,.41f,Ceramic,-14,0,45,.21f);
                Plate(P(0,.402f,0),.209f,.490f,.143f,Orichalcum,-7,0,0,.33f);
                break;
        }
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=1;
            if(map!=10)Socket(P(.129f*s,.127f,.336f),Vector3.forward,map==8 && s<0?.153f:.071f,shellColor,signal,8);
            else Plate(P(.083f*s,.158f,.22f),.123f,.043f,.066f,Halo,0,0,26*s);
            bone=2+side*3;
            for(int j=0;j<2;j++,bone++)
            {
                Pipe(O,Vector3.forward,.129f,.068f,living?shellColor:Steel);
                if(living)Pearl(P(0,0,.42f),.151f,.169f,.56f,relief,-4);
                else Plate(P(0,.046f,.405f),map==7?.436f:.278f,map==7?.438f:.268f,.763f,j==0?Steel:crest,0,0,0,.69f);
                Pipe(O,P(0,0,.087f),.152f,.149f,signal);
            }
            Plate(P(0,.01f,.067f),.283f,.22f,.439f,shellColor);
            if(map==7)
            {
                Plate(P(0,.028f,.073f),.482f,.269f,.658f,Soot);
                for(int j=0;j<5;j++)Plate(P(0,.037f,-.17f+j*.123f),.498f,.242f,.066f,Steel);
            }
            if(living) for(int j=-1;j<=1;j++)
                Pipe(P(j*.075f,.024f,.156f),P(j*.118f,-.06f,.418f),.065f,.003f,crest,5);

            bone=8+side*3;
            var elbow=P(.182f*s,-.145f,.361f);
            Pipe(O,elbow,.156f,.091f,shellColor);
            if(living) Pearl(P(s*.068f,.037f,0),.223f,.243f,.26f,relief);
            else Plate(P(s*.104f,.043f,0),.448f,.433f,.474f,crest,12,0,21*s,.73f);
            if(map==6)for(int j=0;j<3;j++)
                Crystal(O,P(s*(.261f+.132f*j),.49f-.105f*j,.171f-.141f*j),.137f,IceShelf);
            if(map==9) Fungus(P(.163f*s,.057f,.033f),.259f,.251f);
            bone++;
            Pipe(O,P(0,0,.48f),.122f,.092f,shellColor);
            if(living) Pearl(P(0,0,.21f),.163f,.148f,.265f,relief);
            else Plate(P(0,0,.237f),.321f,.306f,.43f,Steel,-2,0,0,.82f);
            Socket(P(.144f*s,0,0),Vector3.right*s,.118f,crest,signal,8);
            bone++;
            Pearl(O,.14f,.131f,.122f,shellColor);
            if(side==1)
            {
                for(int j=-1;j<=1;j++)Horn(P(j*.051f,0,0),P(j*.119f,.079f,.23f),P(j*.077f,-.011f,.34f),.051f,relief,crest);
            }
            else switch(map)
            {
                case 6:
                    for(int i=-1;i<=1;i++) Crystal(O,P(i*.194f,-.129f,.998f-.143f*Abs(i)),.152f,IceShelf);
                    break;
                case 7:
                    Pipe(O,P(.23f,0,.73f),.139f,.096f,Soot);
                    Plate(P(.284f,.044f,.82f),.69f,.459f,.401f,Copper,0,26);
                    for(int i=-1;i<=1;i++)Plate(P(.386f,.109f*i,.988f),.456f,.034f,.069f,Ember,0,26);
                    break;
                case 8:
                    for(int j=-1;j<=1;j+=2)
                    {
                        Plate(P(.21f*j,0,.431f),.176f,.291f,.79f,j<0?Rust:Steel,0,j*15,0,.63f);
                        Plate(P(.18f*j,0,.852f),.149f,.202f,.371f,AmberLamp,0,-j*46,0,.28f);
                    }
                    break;
                case 9:
                    for(int i=-1;i<=1;i++)
                        Horn(O,P(.14f+i*.183f,.36f,.591f),P(.117f,.24f+i*.086f,.848f),.065f,Orchid,Phosphor);
                    break;
                default:
                    Frond(O,P(.46f,.082f,1.053f),P(.236f,.109f,-.096f),Ceramic,Halo);
                    Frond(O,P(.46f,.082f,1.053f),P(0,.285f,0),Orichalcum,Halo);
                    break;
            }
            bone=14+side;
            if(map==6)Crystal(O,P(.291f*s,.694f,-.391f),.184f,IceShelf);
            if(map==7)
            {
                var top=P(.141f*s,.584f,-.214f);
                Pipe(O,top,.114f,.157f,Soot);
                Socket(top,top,.171f,Copper,Ember);
            }
            if(map==8)
            {
                if(s<0)
                {
                    Plate(P(.179f*s,.182f,-.047f),.336f,1.12f,.234f,RustedSteel,-9,0,-17*s);
                    for(int j=0;j<4;j++)Plate(P(.173f*s,.087f+j*.124f,.076f),.313f,.053f,.057f,AmberLamp,0,0,22*s);
                }
                else
                {
                    Pipe(O,P(.56f,.59f,0),.096f,.12f,Steel);
                    Plate(P(.562f,.84f,0),.22f,.587f,.321f,Rust);
                    Pipe(P(.566f,.848f,0),P(.566f,.896f,.55f),.046f,.021f,Aluminium);
                    Horn(P(.566f,.896f,.55f),P(.745f,.581f,.55f),P(.522f,.601f,.55f),.043f,AmberLamp,Steel);
                }
            }
            if(map==9)for(int j=0;j<4;j++)
                Horn(O,P(.43f*s,.45f-j*.109f,-.404f),P((.811f-.056f*j)*s,-.433f-.211f*j,-.29f),.057f,Inkcap,Phosphor);
            if(map==10)for(int j=0;j<4;j++)
            {
                Plate(P((.219f+.158f*j)*s,.298f-.111f*j,0),.178f,.919f-.108f*j,.088f,Ceramic,0,0,-s*(19+13*j));
                Plate(P((.219f+.158f*j)*s,.298f-.111f*j,.053f),.069f,.651f-.111f*j,.028f,Halo,0,0,-s*(19+13*j));
            }
        }
    }

    void AreaForm(int map)
    {
        if(map<=5)
        {
            Conductor();
            if(map==4)for(int s=-1;s<=1;s+=2)
            {
                bone=0;
                var mast=P(.841f*s,.488f,-.225f);
                Pipe(O,mast,.096f,.053f,Copper);
                for(int i=0;i<4;i++)
                    Plate(mast+P(.051f*s*i,.104f*i,0),.254f,.072f,.219f,i%2==0?Palladium:Violet,0,0,-17*s);
            }
            return;
        }
        bool lamp=map==9;
        if(lamp)
        {
            Pearl(O,.315f,.58f,.313f,Inkcap);
            Pearl(P(0,.555f,0),.221f,.36f,.198f,Phosphor);
            for(int i=0;i<10;i++)
            {
                var d=R(0,i*36,0)*P(0,0,.52f);
                Horn(d*.31f,d*1.31f+Vector3.up*.741f,d*.176f+Vector3.up*.983f,.064f,Orchid,Violet);
                Horn(d+Vector3.up*.382f,d*1.17f+Vector3.up*.281f,d+Vector3.down*(.19f+.165f*Cos(i*2.7f)),.023f,Orchid,Phosphor);
            }
        }
        if(map==6)
        {
            Pearl(O,.285f,.369f,.312f,Navy);
            for(int i=0;i<7;i++)
                Crystal(O,R(0,51*i,0)*P(0,i%2==0?.83f:-.75f,.348f),.157f,IceShelf);
        }
        if(map==7)
        {
            Pipe(P(0,-.38f,0),P(0,.477f,0),.376f,.517f,Soot,12);
            for(int i=0;i<3;i++)
                Pipe(P(0,.143f*i,0),P(0,.143f*i+.065f,0),.473f+.021f*i,.487f+.021f*i,i==0?Ember:Copper,12);
            Socket(P(0,.493f,0),Vector3.up,.548f,Copper,Ember);
            for(int i=-1;i<=1;i++)Crystal(P(i*.224f,.323f,0),P(i*.244f,.76f+.17f*Cos(i*3),0),.074f,Amber);
        }
        if(map==8)
        {
            Plate(O,1.044f,.601f,.884f,RustedSteel);
            Plate(P(0,.172f,.171f),.923f,.341f,.753f,Rust);
            for(int s=-1;s<=1;s+=2)
            {
                Plate(P(.644f*s,0,0),.319f,.524f,1.061f,Steel,-13);
                Socket(P(.642f*s,-.268f,-.114f),Vector3.down,.195f,Rust,AmberLamp);
            }
        }
        if(map==10)
        {
            Pearl(O,.404f,.37f,.424f,Onyx);
            for(int i=0;i<12;i++)
            {
                var q=R(0,0,i*30);
                Plate(q*P(0,.622f,-.255f),.308f,.076f,.251f,i%2==0?Ceramic:Orichalcum,0,0,i*30);
                Pearl(q*P(0,.74f,-.201f),.053f,.053f,.053f,Halo);
            }
        }
        bone=1;
        Socket(P(0,0,.173f),Vector3.forward,.254f,crest,signal);
        Pearl(P(0,0,.189f),.129f,.129f,.088f,signal);
        int petals=lamp?7:3;
        for(int i=0;i<petals;i++)
        {
            bone=2+i;
            if(lamp)
            {
                Horn(O,P(0,.363f,.172f),P(0,.376f,.532f),.061f,Orchid,Phosphor);
                Pearl(P(0,.376f,.517f),.071f,.073f,.074f,Phosphor);
            }
            else if(map==6)
            {
                Crystal(O,P(0,.524f,.334f),.151f,Glacier);
                Crystal(O,P(.229f,.349f,.307f),.093f,IceShelf);
            }
            else if(map==7)
            {
                Plate(P(0,.064f,.194f),.438f,.226f,.592f,Copper,21,0,0,.71f);
                Plate(P(0,.008f,.433f),.251f,.084f,.189f,Ember);
            }
            else if(map==8)
            {
                for(int s=-1;s<=1;s+=2)
                    Plate(P(.141f*s,.11f,.212f),.103f,.286f,.569f,Rust,-11,s*9);
                Plate(P(0,0,.059f),.35f,.254f,.142f,Steel);
            }
            else
                Frond(O,P(0,.623f,.43f),P(.24f,0,0),Ceramic,Halo);
        }
        if(planet!=3)
            for(int i=0;i<4;i++) Stilt(2+petals+i*2,lamp?.071f:map==7?.185f:.121f,!lamp);
    }
}
}
