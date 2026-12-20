namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Extend the existing single-weight mesh builder. Each species has its own mesh
// and skeleton, shared by every live specimen in this scene.
internal sealed partial class DuneBeastModel
{
    static readonly Color32
        Navy=new(21,32,63,134), Ocean=new(28,114,139,134), Reef=new(233,90,81,134),
        Copper=new(221,116,69,65), Rain=new(61,56,138,134), Violet=new(164,112,251,255),
        Amberwood=new(112,60,37,134), Moss=new(32,106,65,134), Leaf=new(107,183,63,134),
        Sap=new(255,169,22,255), Rose=new(242,84,108,134), Palladium=new(188,214,231,65);
    int planet;
    Color32 shellColor, relief, signal, crest;
    static readonly string[] colonyNames={
        "Breaker","Tide reaper","Capacitor","Press","Guardian of the deep",
        "Storm ray","Wingguard","Arc walker","","Thunderlord",
        "Sixfoot","Keeper","Bloom","","Root mother",
        "Rimefang","Ice keeper","Cryopod","","Leviathan",
        "Slag crawler","Castellan","Smelter","","Hephaestus",
        "Kite","Collector","Yard drone","","Salvager",
        "Lurker","Spore shepherd","Lantern","","Mycelium",
        "Kestrel","Hierophant","Orrery","","Arbiter"
    };

    internal Mesh CreateColony(int map,int kind,int count)
    {
        planet=ColonyBeast.Anatomy(map,kind);
        shellColor=map==3?Navy:map==4?Indigo:Amberwood;
        relief=map==3?Ocean:map==4?Rain:Moss;
        signal=map==3?Ice:map==4?Violet:Sap;
        crest=map==3?Reef:map==4?Palladium:Leaf;
        if(map>=6)OuterPalette(map);
        switch(kind)
        {
            case 0: HuntForm(map); break;
            case 1: GuardForm(map); break;
            case 2: AreaForm(map); break;
            default:
                if(map==4) StormEngine();
                else
                {
                    if(map>=6) OuterBoss(map); else Sovereign(kind==3);
                    if(kind==4) ApexSilhouette(map);
                }
                break;
        }
        var mesh=new Mesh{name=colonyNames[(map-3)*5+kind]};
        if(coords.Count>65534) mesh.indexFormat=IndexFormat.UInt32;
        var bind=new Matrix4x4[count];
        for(int i=0;i<count;i++)bind[i]=Matrix4x4.identity;
        mesh.SetVertices(coords);
        mesh.SetColors(tints);
        mesh.SetUVs(0,coords);
        mesh.SetTriangles(faces,0);
        mesh.bindposes=bind;
        mesh.boneWeights=weights.ToArray();
        mesh.RecalculateNormals();
        mesh.UploadMeshData(false);
        return mesh;
    }

    // Thin, two-sided membrane. The swollen centre vein catches light at
    // grazing angles and the sockets articulate independently at the root.
    void Frond(Vector3 root,Vector3 tip,Vector3 span,Color32 paint,Color32 mid)
    {
        var rib=Vector3.Lerp(root,tip,.43f);
        var pad=Vector3.Cross(tip-root,span).normalized*span.magnitude*.19f;
        for(int s=-1;s<=1;s+=2)
        {
            int k=coords.Count;
            V(root,paint);V(rib-span*s,paint);V(tip,mid);V(rib+span*s,paint);V(rib+pad*s,mid);
            for(int i=0;i<4;i++)Tri(k+i,k+(i+1)%4,k+4);
        }
    }

    void Stilt(int first,float radius,bool mechanical)
    {
        bone=first;
        Pipe(P(0,0,-.045f),Vector3.forward,radius*.79f,radius*.6f,mechanical?Steel:shellColor,7);
        if(mechanical)
        {
            Plate(P(0,.01f,.34f),radius*1.9f,radius*1.69f,.73f,Steel,0,0,0,.79f);
            Plate(P(0,radius*.47f,.36f),radius*1.3f,radius,.52f,crest);
        }
        else Pearl(P(0,.02f,.43f),radius,radius,.56f,relief,0,0,0,.18f,8);
        bone++;
        Pearl(O,radius,radius,.13f,shellColor,0,0,0,0,7);
        Pipe(P(0,0,-.04f),P(0,0,1.012f),radius*.78f,.013f,mechanical?Aluminium:Bone,6);
        Pipe(O,P(0,0,.65f),radius,radius*.35f,mechanical?Steel:relief,7);
        Pipe(P(0,0,.1f),P(0,0,.15f),radius,radius*.94f,signal,7);
        if(!mechanical) Horn(O,P(0,radius*1.75f,.08f),P(0,radius*1.87f,.27f),radius*.52f,shellColor,crest);
    }

    void Hunter()
    {
        bool reef=planet==3;
        int pairs=reef?2:3;
        Carapace(O,.374f,.26f,.658f,shellColor,0,0,0,-.28f);
        for(int i=0;i<5;i++)
        {
            float t=i*.125f;
            Pearl(P(0,.135f-t*.2f,.21f-t),.406f-t*.25f,.19f,.217f,relief,29,0,0,.08f,8);
            for(int s=-1;s<=1;s+=2)
                Frond(P(s*(.29f-t*.2f),.12f,.29f-t),P(s*(.56f-t*.18f),.33f+.07f*i,-.05f-t),
                    P(0,.105f,.016f),crest,i%2==0?signal:Bone);
        }
        bone=1;
        Pearl(P(0,.048f,.2f),.32f,.204f,.344f,shellColor,-4,0,0,.15f);
        Pearl(P(0,.12f,.193f),.29f,.184f,.35f,relief,4,0,0,.15f);
        Pearl(P(0,-.053f,.31f),.24f,.043f,.252f,Wine);
        for(int s=-1;s<=1;s+=2)
        {
            for(int i=0;i<3;i++)
            {
                var socket=P(s*(.114f+.064f*i),.087f+.026f*i,.488f-.077f*i);
                Pearl(socket,.079f,.067f,.061f,Void,0,28*s,12*s,0,7);
                Pearl(socket+P(s*.022f,0,.021f),.064f,.044f,.058f,signal,0,28*s,12*s,0,7);
            }
            Horn(P(.19f*s,.15f,.19f),P(.365f*s,.257f,.07f),P(.39f*s,reef?.43f:.67f,-.21f),.096f,relief,Bone);
            for(int j=0;j<4;j++)
                Pipe(P(.18f*s,-.013f,.41f-.065f*j),P(.15f*s,-.186f+.016f*j,.479f-.071f*j),.035f,.002f,Bone,5);
        }
        bone=2;
        Pearl(P(0,-.035f,.24f),.234f,.08f,.276f,shellColor,4,0,0,.1f,8);
        for(int s=-1;s<=1;s+=2)
        {
            Horn(P(s*.158f,0,.13f),P(s*.294f,-.098f,.54f),P(s*.13f,.181f,.578f),.105f,crest,Bone);
            for(int j=0;j<3;j++)
                Pipe(P(.122f*s,-.035f,.434f-.078f*j),P(.099f*s,.087f,.47f-.069f*j),.03f,0,Bone,5);
        }
        for(int j=0;j<pairs*2;j++)Stilt(3+j*2,.115f,false);
        int tail=3+pairs*4;
        for(int i=0;i<2;i++)
        {
            bone=tail+i;
            Pipe(O,P(0,0,-.43f),.165f-.063f*i,.102f-.068f*i,shellColor,9);
            for(int k=0;k<3;k++)
                Pipe(P(0,0,-.13f*k),P(0,0,-.13f*k-.105f),.167f-.062f*i-k*.019f,.135f-.062f*i-k*.019f,relief,8);
        }
        for(int s=-1;s<=1;s+=2)
            Frond(P(0,0,-.31f),P(.227f*s,.171f*s,-.72f),P(0,.139f,.04f),crest,signal);
        bone=tail+2;
        for(int i=0;i<5;i++)
        {
            float t=i*.2f;
            var a=P(0,0,.19f-.54f*t);
            var b=P(0,.56f-.23f*t,.012f-.68f*t);
            Pipe(a,b,.047f,.005f,crest,6);
            Frond(a,b,P(0,0,.159f),relief,signal);
        }
    }

    void Manta()
    {
        Carapace(O,.35f,.159f,.665f,Navy,0,0,0,-.33f);
        for(int j=0;j<4;j++)
            Plate(P(0,.13f,.3f-j*.16f),.39f-j*.055f,.066f,.149f,j==0?Violet:Rain,12,0,0,.68f);
        bone=1;
        Pearl(P(0,.01f,.111f),.51f,.134f,.236f,Rain,0,0,0,.19f);
        for(int s=-1;s<=1;s+=2)
        {
            bone=1;
            Horn(P(s*.309f,.016f,.162f),P(.406f*s,-.179f,.396f),P(s*.286f,.046f,.612f),.111f,Palladium,Violet);
            Socket(P(s*.213f,.042f,.296f),P(s*.31f,.2f,1),.093f,Navy,Ice,8);
            int wing=s<0?2:4;
            bone=wing;
            Pearl(P(s*.292f,0,-.02f),.49f,.107f,.409f,Rain,0,s*16,0,0,9);
            for(int i=0;i<6;i++)
            {
                float t=i/5f;
                Frond(P(0,0,.41f-.48f*t),P(s*(.796f-.27f*t),0,.242f-.814f*t),P(0,.052f,.164f),i%2==0?Rain:Navy,i<2?Violet:Palladium);
            }
            bone=wing+1;
            for(int i=0;i<7;i++)
            {
                float t=i/6f;
                Frond(P(-s*.212f,0,.278f-.6f*t),P(s*(.83f-t*.70f),0,-.053f-t*.76f),P(0,.017f,.122f),i%2==0?Rain:Indigo,i<2?Ice:Violet);
            }
        }
        for(int i=0;i<3;i++)
        {
            bone=i+6;
            Pipe(O,P(0,0,-.344f),.12f-.035f*i,.085f-.035f*i,Indigo,8);
            Pipe(O,P(0,0,-.048f),.131f-.035f*i,.129f-.035f*i,Violet,8);
        }
        Frond(P(0,0,-.21f),P(0,.096f,-.54f),P(.103f,0,0),Palladium,Ice);
    }

    // Three exosuits: asymmetrical salvage forks and telescoping hooked
    // mantle, solar vanes, then a shoulder shield of living bark.
    void Sentinel()
    {
        bool solar=planet==4, vine=planet==5;
        Plate(P(0,.021f,0),.697f,.521f,.53f,shellColor,-9,0,0,.81f);
        Plate(P(0,-.416f,-.062f),.545f,.277f,.399f,Steel,-7);
        Pipe(P(0,-.41f,-.052f),O,.154f,.219f,Void);
        for(int i=0;i<3;i++)
            Plate(P(0,-.37f+i*.095f,.089f),.403f,.071f,.228f,relief,9);
        Socket(P(0,.014f,.267f),Vector3.forward,.153f,Brass,signal);
        Plate(P(0,.178f,-.256f),.538f,.628f,.265f,Steel,-14);
        bone=1;
        if(!solar)
        {
            Pearl(P(0,.087f,0),.205f,.262f,.219f,shellColor);
            Carapace(P(0,.156f,.02f),.264f,.247f,.243f,relief,17);
            Plate(P(0,.103f,.162f),.371f,.205f,.219f,Void,7,0,0,.53f);
        }
        else
        {
            Plate(P(0,.136f,-.008f),.344f,.442f,.432f,Palladium,-22,0,0,.37f);
            Plate(P(0,.121f,.178f),.373f,.128f,.15f,Indigo);
            Socket(P(0,.125f,.26f),Vector3.forward,.076f,Indigo,Violet,8);
        }
        for(int side=0;side<2;side++)
        {
            int s=2*side-1;
            bone=0;
            Plate(P(s*.26f,.139f,.203f),.252f,.304f,.186f,solar?Pale:relief,-8,24*s,-22*s,.82f);
            for(int i=0;i<4;i++)
            {
                float y=.105f-i*.068f;
                Plate(P(s*.326f,y,.183f),.123f,.029f,.15f,signal,0,s*29,13*s);
            }
            if(vine)
                Horn(P(s*.067f,-.402f,.22f),P(s*.57f,-.22f,.196f),P(s*.321f,.321f,-.06f),.094f,Amberwood,Leaf);

            bone=1;
            Plate(P(.094f*s,.153f,.24f),.19f,.048f,.088f,signal,0,s*24,s*15,.71f);
            if(!solar)
                Horn(P(.142f*s,.238f,.072f),P(.358f*s,.428f,.162f),P(.347f*s,vine?.684f:.435f,-.346f),.077f,relief,vine?Leaf:Bone);
            else
                Plate(P(s*.162f,.225f,-.076f),.071f,.55f,.13f,Copper,-28,0,-13*s,.54f);
            for(int k=0;k<3;k++)
                Pipe(P(.071f*s,.11f,.214f-.042f*k),P((.064f+.016f*k)*s,-.04f,.269f-.031f*k),.023f,.009f,solar?Steel:Bone,5);

            int leg=2+side*3;
            bone=leg;
            Plate(P(0,0,.408f),.206f,.229f,.944f,Steel,0,0,0,.73f);
            Plate(P(.044f*s,.064f,.427f),.192f,.155f,.664f,relief);
            Pipe(P(-s*.087f,0,.21f),P(-s*.087f,0,.90f),.039f,.039f,Brass,6);
            bone++;
            Socket(P(s*.128f,0,0),Vector3.right*s,.118f,Steel,signal,8);
            Pipe(O,Vector3.forward,.098f,.067f,Aluminium,7);
            Plate(P(0,.077f,.353f),.237f,.174f,.767f,side==0?crest:relief,0,0,0,.65f);
            Plate(P(0,.145f,.204f),.132f,.078f,.255f,Steel);
            Pipe(P(.09f*s,0,.384f),P(.09f*s,0,.905f),.041f,.029f,Rubber,6);
            bone++;
            Plate(P(0,.013f,.064f),.218f,.174f,.409f,Rubber,6);
            Plate(P(0,.066f,.094f),.212f,.173f,.288f,Steel,21,0,0,.68f);
            for(int j=-1;j<=1;j+=2)
                Pipe(P(j*.049f,.018f,.151f),P(j*.091f,-.081f,.34f),.060f,.004f,vine?Bone:Aluminium,6);

            bone=8+side*3;
            Pipe(O,P(s*.182f,-.145f,.361f),.127f,.098f,Steel);
            var pad=P(s*.101f,.045f,.058f);
            if(solar) Plate(pad,.417f,.375f,.451f,side==0?Palladium:Orange,0,11*s,12*s,.71f);
            else
            {
                Carapace(pad,.247f,.24f,.253f,relief,0,0,-16*s);
                for(int k=0;k<3;k++)
                    Horn(pad+P(s*.097f,.088f,.094f-.085f*k),pad+P(s*.229f,.22f,.064f-.086f*k),
                        pad+P(s*.297f,.292f,.03f-.117f*k),.079f,crest,vine?Leaf:Bone);
            }
            bone++;
            Plate(P(0,0,.21f),.229f,.256f,.543f,Steel,0,0,0,.76f);
            Plate(P(.07f*s,.046f,.213f),.154f,.235f,.386f,relief,0,0,0,.68f);
            Socket(P(.129f*s,0,.015f),Vector3.right*s,.116f,Brass,signal,8);
            if(side==1)
            {
                bone++;
                if(vine)
                {
                    for(int i=-2;i<=2;i++)
                    {
                        float x=i*.137f;
                        Pearl(P(x,.152f-Abs(x)*.25f,.141f),.115f,.551f-Abs(x)*.5f,.128f,Moss,0,0,-i*8);
                        Frond(P(x,-.2f,.23f),P(x*1.35f,.671f-Abs(x),.229f),P(.136f,.04f,0),Leaf,i==0?Sap:Bone);
                    }
                }
                else for(int k=-1;k<=1;k++)
                    Horn(P(.078f*k,0,0),P(.135f*k,.092f,.221f),P(.066f*k,-.078f,.378f),.061f,Steel,crest);
            }
            bone=14+side;
            if(solar)
            {
                // Inset cells and missing edges break up these repurposed panels.
                for(int i=0;i<4;i++)
                {
                    float y=i*.172f;
                    float length=1.13f-.105f*Abs(i-2)-(side==1 && i==2?.31f:0);
                    var p=P(length*.51f*s,y,0);
                    Plate(p,length,.155f,.067f,Steel);
                    for(int k=0;k<4;k++)
                        Plate(p+P((k-1.5f)*length*.237f,0,.04f),length*.218f,.117f,.023f,Rain);
                    Plate(p+P(0,.076f,.037f),length,.018f,.024f,i==3?Ice:Palladium);
                }
            }
            else
                for(int k=0;k<4;k++)
                {
                    var v=P(s*(.446f+.1f*k),.729f-.16f*k,-.21f-.058f*k);
                    Frond(O,v,P(s*.099f,-.051f,.071f),vine?Moss:Reef,vine?Leaf:Ice);
                    Pipe(O,v,.031f,.005f,shellColor,5);
                }
        }
        bone=10;
        Socket(P(-.111f,0,.055f),Vector3.left,.108f,Brass,signal,8);
        if(planet==3)
        {
            Horn(O,P(-.14f,.061f,.687f),P(.46f,.082f,1.053f),.116f,Navy,Ice);
            Horn(P(0,-.027f,.08f),P(-.035f,-.136f,.688f),P(.46f,.082f,1.053f),.076f,Ocean,Ice);
            for(int i=0;i<5;i++)
                Pipe(P(i*.016f,-.043f,i*.096f+.25f),P(.133f+i*.025f,-.093f,i*.11f+.346f),.043f,.002f,Ice,5);
        }
        else if(solar)
        {
            for(int i=0;i<3;i++)
            {
                Plate(P(0,i*.135f-.12f,.462f),.102f,.136f,1.04f-.061f*i,i==1?Rain:Palladium,-5*i,7*i,0,.16f);
                Plate(P(-.052f,i*.134f-.12f,.434f),.024f,.047f,.77f,Violet,-5*i,7*i);
            }
        }
        else
        {
            Carapace(P(0,0,.42f),.184f,.164f,.533f,Amberwood);
            for(int k=0;k<5;k++)
                Horn(P(0,.04f,.16f+k*.126f),P(0,.29f,.22f+k*.123f),P(.117f,.24f,.34f+k*.127f),.078f,Moss,Sap);
        }
    }

    void Conductor()
    {
        bool bloom=planet==5;
        if(bloom)
        {
            Carapace(P(0,-.118f,0),.41f,.447f,.37f,Amberwood);
            for(int i=0;i<7;i++)
            {
                var q=R(0,i*360f/7,0);
                Horn(P(0,.172f,0),q*P(0,-.075f,.588f),q*P(0,-.579f,.19f),.094f,Moss,Leaf);
            }
        }
        else
        {
            Pearl(O,.428f,.389f,.36f,shellColor);
            for(int i=0;i<6;i++)
            {
                float y=.141f-.07f*i, r=.408f-Abs(y)*.19f;
                Pipe(P(0,y-.024f,0),P(0,y+.024f,0),r,r,i%2==0?Copper:Steel,12);
            }
            for(int s=-1;s<=1;s+=2)
                Horn(P(s*.23f,.22f,0),P(s*.52f,.42f,0),P(s*.41f,.684f,.051f),.087f,Palladium,signal);
        }
        bone=1;
        Socket(P(0,0,.092f),Vector3.forward,.267f,bloom?Rose:Brass,signal);
        for(int i=0;i<6;i++)
        {
            var q=R(0,0,i*60);
            Plate(q*P(0,.208f,.125f),.061f,.086f,.056f,signal,0,0,i*60);
        }
        int petals=bloom?7:3;
        for(int i=0;i<petals;i++)
        {
            bone=i+2;
            if(bloom)
            {
                Frond(O,P(0,.617f,.19f),P(.198f,0,0),Rose,Sap);
                Frond(P(0,0,.03f),P(0,.582f,.252f),P(.121f,0,0),Rose,Bone);
                Pearl(P(0,.097f,.141f),.069f,.112f,.073f,Sap,0,0,0,0,7);
            }
            else
            {
                Plate(P(0,.159f,.014f),.49f,.376f,.177f,Steel,-17,0,0,.72f);
                Plate(P(0,.154f,.087f),.438f,.33f,.124f,Palladium,-17,0,0,.78f);
                Plate(P(0,.174f,.149f),.306f,.073f,.065f,signal,-17);
                Socket(P(0,.39f,.014f),Vector3.up,.086f,Brass,signal,8);
            }
        }
        if(planet!=3)
            for(int i=0;i<4;i++)Stilt(2+petals+i*2,.104f,!bloom);
    }

    // Both the spillway and the garden grew around old pumping gear.
    void Sovereign(bool press)
    {
        bool roots=planet==5, hydro=planet==3 && !press;
        if(press)
        {
            Plate(O,2.38f,1.98f,1.82f,Steel,-7);
            Plate(P(0,.71f,-.2f),2.08f,1.264f,1.87f,Orange,-6);
            Plate(P(0,.78f,.776f),1.69f,.544f,.246f,Void);
            Plate(P(0,.8f,.9f),1.47f,.102f,.06f,Beam);
            for(int i=-2;i<=2;i++)
                Plate(P(i*.241f,1.216f,-.311f),.157f,.486f,.966f,Steel,-22);
            for(int s=-1;s<=1;s+=2)
            {
                Pipe(P(.824f*s,.57f,-.701f),P(.824f*s,1.621f,-.701f),.166f,.166f,Steel);
                Pipe(P(.824f*s,1.627f,-.701f),P(.824f*s,1.682f,-.701f),.172f,.172f,Amber);
            }
        }
        else
        {
            Carapace(O,1.27f,1.37f,1.23f,shellColor,-8,0,0,.129f,16);
            for(int i=0;i<6;i++)
            {
                float y=-.906f+i*.331f;
                float r=1.36f-y*y*.39f;
                Pipe(P(0,y-.105f,0),P(0,y+.031f,0),r,r+.048f,i%2==0?relief:shellColor,16);
            }
            Pearl(P(0,.776f,.351f),.926f,.671f,.87f,relief,9,0,0,.06f,12);
            for(int s=-1;s<=1;s+=2)
            {
                for(int i=0;i<3;i++)
                {
                    float x=s*(.25f+i*.178f);
                    var pos=P(x,.814f+.068f*i,1.267f-.116f*i);
                    Pearl(pos,.178f,.111f,.155f,Void,0,23*s,16*s,0,8);
                    Pearl(pos+P(s*.035f,0,.028f),.142f,.072f,.154f,signal,0,23*s,16*s,0,8);
                }
                Horn(P(s*.566f,.968f,.672f),P(s*1.168f,1.756f,.991f),P(s*.948f,1.996f,-.46f),.227f,crest,Bone);
                for(int j=0;j<3;j++)
                    Horn(P(s*(.29f+.108f*j),.608f,1.017f),P(s*(.381f+.163f*j),.424f,1.402f),
                        P(s*(.212f+.135f*j),.244f,1.471f),.089f,relief,Bone);
            }
            if(roots)
                for(int k=0;k<8;k++)
                {
                    var q=R(0,k*45,0);
                    Horn(q*P(0,-1.05f,.812f),q*P(.944f,.04f,1.47f),q*P(.37f,1.206f,.432f),.231f,Amberwood,Moss);
                }
        }
        bone=1;
        Socket(O,Vector3.forward,.713f,press?Steel:relief,press?Amber:signal,20);
        for(int i=0;i<12;i++)
        {
            var q=R(0,0,i*30);
            Plate(q*P(0,.558f,.068f),.13f,.176f,.105f,i%3==0?signal:Brass,0,0,i*30);
        }
        Pearl(P(0,0,.048f),.316f,.316f,.261f,press?Amber:signal,0,0,0,0,12);
        Pearl(P(0,0,.227f),.174f,.174f,.132f,Flare,0,0,0,0,9);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=side+2;
            Plate(P(0,0,.017f),.78f,1.399f,.33f,press?Orange:relief,-4,18*s,0,.79f);
            for(int j=-2;j<=2;j++)
            {
                Plate(P(.053f*s,.222f*j,.171f),.663f,.155f,.172f,press?Steel:shellColor,-8,18*s,11*s);
                Plate(P(.025f*s,.222f*j,.246f),.538f,.039f,.077f,press?Amber:signal,-8,18*s,11*s);
            }
            for(int j=0;j<2;j++)
                Stilt(4+side*4+j*2,press?.344f:.389f,press);

            bone=12+side*2;
            Pipe(O,Vector3.forward,.347f,.28f,press?Steel:shellColor,10);
            Carapace(P(0,.114f,.168f),.55f,.462f,.417f,press?Orange:relief);
            for(int j=0;j<3;j++)
                Plate(P(0,.127f,.527f+.124f*j),.662f-.06f*j,.462f,.064f,j==2?signal:crest);
            bone++;
            if(press)
            {
                Pipe(O,Vector3.forward,.361f,.361f,Aluminium,12);
                for(int j=0;j<4;j++)
                    Pipe(P(0,0,.055f+j*.094f),P(0,0,.128f+j*.094f),.444f,.444f,j==2?Amber:Steel,10);
                Plate(P(0,0,.792f),.964f,.968f,.354f,Orange);
                Plate(P(0,0,.948f),1.052f,1.055f,.138f,Steel);
                for(int i=-1;i<=1;i++)Plate(P(.321f*i,0,1.011f),.137f,.938f,.05f,Amber);
            }
            else
            {
                Pipe(O,P(0,0,.653f),.331f,.204f,shellColor,10);
                Pearl(P(0,0,.394f),.389f,.345f,.312f,relief);
                for(int j=-1;j<=1;j++)
                {
                    var a=P(.168f*j,.05f,.496f);
                    var b=P(.481f*j,.36f,.911f);
                    var c=P(.216f*j,-.23f,1.149f-.095f*Abs(j));
                    Horn(a,b,c,.174f,crest,roots?Sap:Bone);
                    if(hydro)
                        for(int n=0;n<3;n++)
                            Pearl(P(j*.265f,.152f,.673f+.09f*n),.049f,.052f,.042f,Ice,0,0,0,0,6);
                }
            }
            // Five independent vanes on either side give the boss a readable
            // silhouette even in the overhead camera.
            for(int j=0;j<5;j++)
            {
                bone=16+side*5+j;
                if(press)
                {
                    Plate(P(0,.486f,0),.308f,.969f,.19f,Steel);
                    for(int i=0;i<4;i++)Plate(P(0,.206f+.192f*i,.095f),.281f,.095f,.074f,Amber);
                }
                else if(roots)
                {
                    float len=2.569f-j*.128f;
                    var tip=P(0,len,-.323f);
                    Frond(O,tip,P(.57f,0,.23f),Moss,Leaf);
                    Frond(P(0,.096f,.026f),tip+P(0,-.042f,.141f),P(.485f,0,.011f),Rose,Sap);
                    Horn(O,P(.251f,len*.6f,.37f),tip,.113f,Amberwood,Sap);
                    for(int i=0;i<3;i++)
                        Pearl(P(.13f,.407f+i*.295f,.208f),.097f,.136f,.12f,Sap,0,0,0,0,7);
                }
                else
                {
                    var bend=P(s*.446f,1.523f,.462f);
                    var tip=P(s*.586f,2.099f-.105f*j,-.686f);
                    Horn(O,bend,tip,.206f,relief,Ice);
                    Frond(O,tip,P(.304f,.141f,-.106f),Ocean,Reef);
                    for(int i=1;i<=4;i++)
                    {
                        float t=i*.157f;
                        var p=Vector3.Lerp(Vector3.Lerp(O,bend,t),Vector3.Lerp(bend,tip,t),t);
                        Pearl(p+P(-s*.041f,0,.098f),.086f,.11f,.097f,signal,0,0,0,0,7);
                    }
                }
            }
        }
    }
}
}
