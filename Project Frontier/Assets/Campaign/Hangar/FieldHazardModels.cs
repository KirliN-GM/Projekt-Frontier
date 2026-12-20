namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

// The tank shells, graphics and their fittings share a single draw and use
// FrontierShuttle's brushed metal and self-lit paint channels. No extra lights.
internal static class FieldHazardModels
{
    static readonly Color32
        Black=new(25,27,34,255), Carbon=new(47,54,67,255), Steel=new(103,120,139,255),
        Bright=new(185,202,214,255), Gold=new(255,172,26,255), White=new(233,236,215,255),
        Red=new(240,45,43,255), Lacquer=new(255,67,55,255), Wine=new(129,22,22,255),
        Yellow=new(254,165,18,41), Ice=new(115,228,255,41), Aqua=new(15,172,255,41),
        Blue=new(6,87,222,41), Orange=new(245,105,24,255), Glare=new(220,248,255,41);

    static Vector3 Y(float h)=>new(0,h,0);
    static Vector3 P(float x,float y,float z)=>new(x,y,z);

    internal static Mesh Build(HazardKind kind,float height)
    {
        var m=new ColonyMesh(3600);
        m.Frame(Y(-height*.5f));
        switch(kind)
        {
            case HazardKind.Fuel: Fuel(m,height);break;
            case HazardKind.Plasma: Plasma(m);break;
            case HazardKind.Barricade: Cover(m);break;
            case HazardKind.Module: Relay(m,height);break;
            default: Cargo(m);break;
        }
#if UNITY_EDITOR
        m.Check(kind.ToString());
#endif
        return m.Geometry("Field / "+kind);
    }

    static void Fuel(ColonyMesh m,float h)
    {
        // Rolled tank, inset welds, crimped skirt and recessed fill port.
        m.Drum(Y(0),.43f,.48f,.095f,Black,24);
        m.Shell(Y(.095f),.48f,.55f,.08f,Wine);
        m.Shell(Y(.175f),.55f,.573f,.16f,Red);
        m.Shell(Y(.335f),.573f,.54f,.037f,Wine);
        m.Shell(Y(.372f),.54f,.579f,.042f,Red);
        m.Shell(Y(.414f),.579f,.582f,.135f,Lacquer);
        m.Shell(Y(.549f),.582f,.559f,.037f,Wine);
        m.Shell(Y(.586f),.559f,.59f,.04f,Red);
        m.Shell(Y(.626f),.59f,.59f,.91f,Red);
        m.Shell(Y(1.536f),.59f,.537f,.046f,Wine);
        m.Shell(Y(1.582f),.537f,.537f,.085f,Red);
        m.Shell(Y(1.667f),.537f,.583f,.065f,Lacquer);
        m.Shell(Y(1.732f),.583f,.542f,.137f,Red);
        m.Drum(Y(1.869f),.542f,.43f,.133f,Lacquer,24);
        m.Drum(Y(2.003f),.235f,.218f,.03f,Wine,20);
        m.Drum(Y(2.033f),.159f,.146f,.03f,Black);
        m.Drum(Y(2.063f),.071f,.071f,.148f,Gold,8);
        m.Pipe(P(-.104f,2.186f,0),P(.104f,2.186f,0),.046f,Carbon);
        m.Drum(Y(2.21f),.096f,.096f,.04f,Black,10);
        m.Ring(Y(2.251f),.047f,.077f,Gold,12);
        // Rectangular open lifting eyes. Four labels face all camera angles.
        for(int i=0;i<4;i++)
        {
            m.Frame(Y(-h*.5f),90*i);
            if(i%2==0)
            {
                for(int sign=-1;sign<=1;sign+=2)
                    m.Beam(P(.35f,1.959f,sign*.134f),P(.455f,2.189f,sign*.134f),.052f,.05f,Black);
                m.Box(P(.455f,2.19f,0),P(.056f,.048f,.31f),Black);
                m.Box(P(.455f,2.216f,0),P(.037f,.013f,.18f),Steel);
            }
            // Hazard placard and a cut-out flame.
            m.Triangle(P(-.177f,.87f,-.594f),P(0,1.198f,-.594f),P(.177f,.87f,-.594f),Black);
            m.Triangle(P(-.146f,.89f,-.598f),P(0,1.153f,-.598f),P(.146f,.89f,-.598f),Gold);
            m.Triangle(P(-.058f,.95f,-.601f),P(.028f,1.089f,-.601f),P(.061f,.95f,-.601f),Black);
            m.Triangle(P(.059f,.95f,-.601f),P(0,.914f,-.601f),P(-.056f,.944f,-.601f),Black);
            m.Box(P(.29f,1.334f,-.515f),P(.05f,.135f,.04f),Wine,Quaternion.Euler(0,-29,0));
            m.Box(P(0,.48f,-.581f),P(.25f,.076f,.014f),Wine);
            m.Box(P(-.048f,.48f,-.591f),P(.11f,.045f,.014f),White);
            if(i%2!=0)continue;
            // Small stencil G-29 on opposite shoulders.
            string[] stencil={"1111000001110111","1000000000010101","1011011101110111","1001000001000001","1111000001110111"};
            for(int y=0;y<5;y++)
            for(int x=0;x<stencil[y].Length;x++)
            {
                if(stencil[y][x]=='0')continue;
                float a=180-(x-7.5f)*2.46f, altitude=1.852f-y*.023f;
                m.Box(Arc(a,.552f+y*.0069f,altitude),P(.025f,.024f,.018f),Black,Quaternion.Euler(0,a,0));
            }
        }
    }

    static void Plasma(ColonyMesh m)
    {
        // Six vertical light gradients wrap the transparent-looking reservoir.
        const int n=36;
        for(int i=0;i<n;i++)
        {
            var c=(i%6) switch {0=>Blue,1=>Aqua,2=>Ice,3=>Glare,4=>Aqua,_=>Blue};
            m.Put(Arc(i*360/n,.48f,.34f),c);
            m.Put(Arc(i*360/n,.48f,1.91f),c);
            int k=2*i,j=(k+2)%(2*n);
            m.Face(k,j,k+1);m.Face(j,j+1,k+1);
        }
        for(int i=0;i<4;i++)
        {
            var a=Arc(45+90*i,.492f);
            m.Beam(a+Y(.24f),a+Y(2.01f),.071f,.071f,Carbon);
            m.Pipe(a*1.084f+Y(.29f),a*1.084f+Y(1.96f),.018f,Ice,6);
        }
        for(int side=0;side<2;side++)
        {
            float y=side*1.86f;
            m.Drum(Y(y),.566f,.614f,.045f,Steel,24);
            m.Shell(Y(y+.045f),.614f,.614f,.118f,Carbon);
            for(int i=0;i<24;i++)
            {
                float a=i*15;
                m.Quad(Arc(a,.617f,y+.046f),Arc(a+7.5f,.617f,y+.046f),
                       Arc(a+13,.617f,y+.162f),Arc(a+5.5f,.617f,y+.162f),Gold);
            }
            m.Drum(Y(y+.163f),.615f,.567f,.045f,Bright,24);
            m.Drum(Y(y+.208f),.55f,.516f,.072f,Carbon,24);
            m.Drum(Y(y+.28f),.523f,.523f,.042f,Ice,24);
            m.Drum(Y(y+.322f),.543f,.543f,.066f,Steel,24);
            for(int j=0;j<12;j++)
                m.Drum(Arc(j*30,.48f,y+.388f),.026f,.022f,.016f,Bright,6);
        }
        m.Ring(Y(2.249f),.385f,.451f,Black);
        m.Ring(Y(2.25f),.316f,.384f,Ice);
        m.Ring(Y(2.251f),.153f,.313f,Blue);
        m.Drum(Y(2.252f),.146f,.146f,0,Glare,18);
    }

    static void Cargo(ColonyMesh m)
    {
        m.Box(Y(.743f),P(1.49f,1.38f,1.49f),Steel);
        for(int i=0;i<4;i++)
        {
            m.Frame(Y(-.75f),i*90);
            m.Box(P(.74f,.75f,.74f),P(.17f,1.5f,.17f),Carbon);
            m.Box(P(0,.75f,.754f),P(1.25f,.86f,.028f),Carbon);
            m.Box(P(0,.75f,.782f),P(1.18f,.79f,.028f),Steel);
            m.Beam(P(-.57f,.396f,.794f),P(.57f,1.098f,.794f),.082f,.067f,Bright);
            m.Box(P(0,1.421f,.75f),P(1.32f,.157f,.144f),Black);
            m.Box(P(0,.079f,.75f),P(1.32f,.157f,.144f),Black);
            m.Box(P(0,1.438f,.75f),P(.36f,.135f,.154f),Gold);
            m.Box(P(-.39f,1.47f,0),P(.144f,.058f,1.34f),Orange);
        }
    }

    static void Cover(ColonyMesh m)
    {
        m.Box(Y(.72f),P(3.12f,1.17f,.49f),Steel);
        m.Box(Y(1.28f),P(3.2f,.14f,.59f),Carbon);
        for(int i=-1;i<=1;i++)
        {
            m.Box(P(i*1.44f,.67f,0),P(.21f,1.29f,.627f),Carbon);
            m.Box(P(i*1.44f,.1f,0),P(.315f,.2f,.75f),Black);
            m.Box(P(i*1.44f,1.17f,0),P(.24f,.13f,.64f),Bright);
        }
        for(int i=0;i<10;i++)
            m.Box(P(-1.35f+.30f*i,1.244f,0),P(.158f,.199f,.60f),Gold,Quaternion.Euler(0,0,-29));
    }

    static void Relay(ColonyMesh m,float h)
    {
        m.Box(Y(.116f),P(1.65f,.232f,1.65f),Black);
        m.Box(Y(1.14f),P(1.29f,1.95f,1.29f),Carbon);
        for(int i=0;i<4;i++)
        {
            m.Frame(Y(-h*.5f),i*90);
            m.Box(P(.632f,1.14f,.632f),P(.21f,1.88f,.21f),Steel);
            m.Box(P(0,1.22f,-.65f),P(.88f,1.37f,.12f),Orange);
            m.Box(P(0,1.33f,-.721f),P(.72f,.81f,.035f),Black);
            for(int j=0;j<6;j++)
                m.Box(P(0,1.049f+j*.111f,-.757f),P(.57f,.045f,.036f),Yellow);
            m.Box(P(0,2.04f,-.66f),P(1.51f,.158f,.21f),Gold);
        }
        m.Drum(Y(2.073f),.695f,.613f,.175f,Steel,16);
        m.Drum(Y(2.248f),.54f,.519f,.08f,Black,16);
        m.Ring(Y(2.334f),.34f,.476f,Yellow,16);
        m.Drum(Y(2.335f),.26f,.214f,.115f,Yellow,12);
    }
}
}
