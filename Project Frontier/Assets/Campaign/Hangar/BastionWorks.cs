namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

internal static partial class ColonyModel
{
    static void BuildPerimeter(Transform root,int[] levels,Facility selected,ColonyMesh mesh,Material mat)
    {
        int command=Clamp(levels[(int)Facility.Command],1,20);
        int level=Clamp(levels[(int)Facility.Walls],0,Min(command,20));
        new BastionWorks(command,level,selected==Facility.Walls,mesh).Build(root,mat);
    }
}

// Unit vectors in each local frame: +Z away from the core, +X clockwise.
// The command deck determines the shell, while fortification purchases add
// armour and weapons on independent sockets. No defence on an empty parcel.
internal sealed class BastionWorks
{
    const float Radius=ColonyModel.Rampart;
    static readonly float Half=Radius*Tan(22.5f*Deg2Rad);
    static readonly Color32
        Slab=new(181,170,152,255), Chalk=new(222,207,179,255),
        Bone=new(163,149,137,255), Stone=new(129,118,113,255),
        Iron=new(76,80,87,255), Coal=new(42,49,60,255), Soot=new(24,28,37,255),
        Blue=new(50,97,117,255), Firebrick=new(155,66,35,255),
        Saffron=new(244,161,52,255), Glass=new(68,125,155,109),
        Marker=new(198,180,158,255), Ember=new(255,97,26,41),
        Signal=new(76,235,237,41), Shade=new(50,41,43,255);
    internal static readonly Color32 Arc=new(255,143,41,41), White=new(255,239,178,41);
    // Opposing pairs fill the corner pads first, then the four mid-spans.
    static readonly int[] Order={7,0,3,4,1,5,2,6,9,11,8,10};
    static readonly Vector3 Up=Vector3.up;
    readonly ColonyMesh m;
    readonly int hq,level;
    readonly bool selected;
    readonly float rise,thick,crown;
    readonly Color32 cap,lights;
    readonly Vector3[] sockets;

    internal BastionWorks(int command,int grade,bool focus,ColonyMesh mesh)
    {
        m=mesh; hq=command; level=grade; selected=focus;
        rise=.73f+.035f*hq+.016f*level;
        thick=.54f+.012f*hq+.008f*level;
        crown=rise+.25f+.011f*level;
        cap=hq<8?Stone:hq<13?Bone:hq<18?Slab:Chalk;
        lights=focus?Signal:level<10?Arc:White;
        sockets=new Vector3[BastionGuns.CountFor(level)];
    }

    static Vector3 P(float x,float y,float z) => new(x,y,z);
    void Box(float x,float y,float z,float w,float h,float d,Color32 paint) =>
        m.Box(P(x,y,z),P(w,h,d),paint);

    internal void Build(Transform root,Material mat)
    {
        for(int i=0;i<8;i++)
        {
            float yaw=225+i*45;
            m.Frame(ColonyMesh.Arc(yaw,Radius),yaw);
            if(level==0)Survey(i==0);
            else
            {
                bool mid=i%2==1 && System.Array.IndexOf(Order,8+i/2)<sockets.Length;
                float inset=i==0?2.36f:mid?.83f:0;
                Facet(-Half+.76f,-inset,i==0?4:5);
                Facet(inset,Half-.76f,i==0?4:5);
                if(i==0)Gate();
            }
        }
        if(level>0)
        {
            for(int i=0;i<Max(sockets.Length,8);i++)
            {
                int site=Order[i];
                float yaw=site<8?225+site*45+22.5f:270+(site-8)*90;
                float distance=site<8?Radius/Cos(22.5f*Deg2Rad):Radius;
                Vector3 centre=ColonyMesh.Arc(yaw,distance);
                m.Frame(centre,yaw);
                bool armed=i<sockets.Length;
                Pad(armed);
                if(armed)sockets[i]=centre+Up*(crown+.41f);
            }
            if(root)BastionGuns.Install(root,sockets,level,mat);
        }
        m.Frame(Vector3.zero);
    }

    void Survey(bool gate)
    {
        // Embedded service channels and survey bollards mark the footprint.
        // Leave the main access road open until the rampart is constructed.
        for(int side=-1;side<=1;side+=2)
        {
            float first=gate?2.32f:0;
            float mid=(Half+first)*.5f*side;
            Box(mid,.009f,0,Half-first,.034f,.32f,Iron);
            Box(mid,.029f,0,Half-first,.019f,.17f,Coal);
            for(float x=first+.62f;x<Half-.24f;x+=1.38f)
                Box(side*x,.05f,0,.68f,.03f,.085f,selected?Signal:Marker);
            if(!gate && side==-1)continue;
            float end=(gate?2.43f:Half)*side;
            Box(end,.068f,0,.47f,.2f,.47f,Stone);
            Box(end,.25f,0,.22f,.30f,.22f,Saffron);
            Box(end,.405f,0,.24f,.06f,.24f,selected?Signal:Ember);
        }
    }

    void Facet(float left,float right,int panels)
    {
        float mid=(right+left)*.5f;
        float width=right-left;
        float face=thick*.5f;
        float step=width/panels;
        // A stepped apron, curtain and coping share a single continuous core.
        Box(mid,(rise-.17f)/2,0,width+.05f,rise+.17f,thick,Iron);
        Box(mid,.035f,.055f,width+.07f,.39f,thick+.46f,Coal);
        Box(mid,rise+.045f,0,width+.04f,.09f,thick+.12f,Coal);
        Box(mid,rise-.19f,-face-.023f,width,.13f,.051f,level>=12?Blue:Bone);
        if(hq>=9)Box(mid,rise+.174f,-face+.05f,width,.084f,.064f,Iron);
        if(hq>=15)Box(mid,rise*.55f,face+.105f,width,.105f,.09f,Iron);
        // Flat hand-projected foundation shadow. Keep it on the concrete slab.
        Box(mid,.017f,-face-.25f,width,.004f,.53f,Shade);
        for(int j=0;j<panels;j++)
        {
            float x=left+(j+.5f)*step;
            var panel=j==1?Bone:Slab;
            m.Box(P(x,rise*.49f,face+.05f),P(step-.10f,rise-.055f,.16f),panel,Quaternion.Euler(-7,0,0));
            Box(x,rise+.129f,0,step-.063f,.09f,thick+.04f,cap);
            // Recessed inspection hatches and an increasingly wide power rail.
            Box(x,rise+.183f,0,step*.76f,.023f,.18f,Iron);
            Box(x,rise+.203f,0,step*(.14f+level*.028f),.021f,.103f,selected?Signal:level<6?Saffron:Blue);
            if(hq>=10)Box(x,rise*.76f,face+.116f,.47f,.095f,.04f,Coal);
            if(level>=8)
                Box(x,rise*.29f,face+.188f,step-.18f,rise*.28f,.135f,level>=16?Blue:Stone);
            if(level>=12)
                Box(x,rise+.218f,face+.03f,step-.117f,.12f,.168f,level>=18?Chalk:Slab);
        }
        for(int j=0;j<=panels;j++)
        {
            float x=left+j*step;
            // Keep the shared centre seam single-sided.
            if(j==0 && left==0)continue;
            var colour=j==1 ? Firebrick : Stone;
            float rib=.18f+level*.005f;
            m.Box(P(x,rise*.466f,face+.21f),P(rib,rise+.35f,.30f),colour,Quaternion.Euler(-13,0,0));
            Box(x,rise*.47f,-face-.05f,rib,rise+.08f,.18f,Bone);
            Box(x,rise+.164f,.042f,rib+.06f,.121f,thick+.28f,j==1?Saffron:Iron);
            if(j==1)Box(x,rise+.243f,.036f,rib*.67f,.06f,.31f,lights);
        }
    }

    void Gate()
    {
        float height=crown+.43f;
        Box(0,.028f,0,4.92f,.065f,1.56f,Iron);
        for(int side=-1;side<=1;side+=2)
        {
            float x=2.37f*side;
            Box(x,.04f,0,.99f,.41f,1.61f,Coal);
            Box(x,height*.5f,0,.71f,height,1.23f,Slab);
            Box(x,height*.5f,.56f,.40f,height*.95f,.33f,Iron);
            Box(x,height*.59f,.739f,.13f,height*.53f,.038f,lights);
            Box(x,height-.03f,0,.88f,.30f,1.45f,Iron);
            Box(x,height+.165f,0,.70f,.146f,1.23f,Saffron);
            Box(x,height+.30f,0,.29f,.138f,.42f,Ember);
            Box(side*1.012f,height*.421f,0,1.994f,height*.83f,.19f,Coal);
            for(int k=0;k<3;k++)
                Box(side*1.012f,(.167f+.24f*k)*height,.101f,1.72f,height*.19f,.065f,Stone);
            for(int k=0;k<2;k++)
            {
                int sign=2*k-1;
                m.Beam(P(side*1.68f,height*(.45f+.24f*sign),.168f),
                       P(side*.46f,height*.45f,.168f),.11f,.155f,Saffron);
            }
            Box(side*.104f,height*.44f,.14f,.093f,height*.73f,.104f,Iron);
        }
        Box(0,height-.24f,0,4.16f,.38f,1.06f,Iron);
        Box(0,height-.01f,0,3.8f,.084f,1.1f,level>=10?Chalk:Stone);
        Box(0,height-.21f,.54f,1.48f,.12f,.073f,Signal);
        if(hq>=8)
        {
            Box(0,height+.181f,0,2.1f,.33f,.98f,Blue);
            Box(0,height+.175f,.521f,1.78f,.163f,.11f,Glass);
            Box(0,height+.38f,0,2.34f,.09f,1.17f,Slab);
            if(level>=16)
            {
                m.Pipe(P(-.76f,height+.38f,0),P(-.76f,height+.97f,0),.052f,Coal);
                Box(-.76f,height+.98f,0,.114f,.129f,.115f,Ember);
            }
        }
    }

    void Pad(bool armed)
    {
        float radius=1.05f+.006f*level;
        m.Drum(P(0,-.17f,0),radius+.16f,radius,.49f,Coal,8);
        m.Drum(P(0,.31f,0),radius,radius-.16f,crown-.4f,Stone,8);
        m.Drum(P(0,crown-.26f,0),radius+.064f,radius+.064f,.17f,Iron,8);
        m.Drum(P(0,crown-.095f,0),radius,radius,.098f,cap,8);
        for(int i=-1;i<=1;i++)
        {
            var vector=ColonyMesh.Arc(i*45);
            m.Beam(vector*radius+Up*.07f,vector*(radius-.18f)+Up*(crown-.166f),.32f,.24f,Bone);
            m.Box(vector*(radius+.084f)+Up*(crown-.18f),P(.37f,.067f,.059f),lights,Quaternion.Euler(0,i*45,0));
        }
        m.Drum(Up*crown,.86f,.86f,.095f,Coal,12);
        m.Ring(Up*(crown+.103f),.68f,.79f,armed?Saffron:Iron,12);
        if(!armed)
        {
            m.Drum(Up*(crown+.105f),.57f,.44f,.14f,Iron,8);
            return;
        }
        m.Drum(Up*(crown+.10f),.61f,.48f,.213f,Iron,12);
        if(level>=6)m.Drum(Up*(crown+.194f),.63f,.63f,.06f,Blue,12);
    }

    internal static ColonyMesh Gun(float length,int grade,bool twin)
    {
        var g=new ColonyMesh();
        var shell=grade<8 ? Slab : grade<15 ? Saffron : Chalk;
        g.Box(P(0,.033f,-.076f),P(.99f,.50f,.98f),Coal);
        g.Box(P(0,.128f,-.146f),P(.86f,.481f,.85f),shell);
        g.Box(P(0,.38f,-.22f),P(.51f,.12f,.41f),Iron);
        g.Box(P(0,.403f,.023f),P(.374f,.078f,.09f),Signal);
        for(int side=-1;side<=1;side+=2)
        {
            var q=Quaternion.Euler(0,0,-90*side);
            g.Drum(P(side*.41f,0,-.043f),.33f,.26f,.26f,Iron,8,q);
            g.Drum(P(side*.663f,0,-.043f),.174f,.174f,.038f,Saffron,8,q);
            if(grade>=13)
                g.Box(P(.54f*side,.22f,-.127f),P(.26f,.28f,.70f),Blue);
            if(grade>=18)
                g.Box(P(.54f*side,.38f,-.127f),P(.092f,.052f,.47f),Signal);
            if(!twin && side>0)continue;
            float x=twin?.216f*side:0;
            float bore=twin?.109f:.139f;
            g.Pipe(P(x,0,.28f),P(x,0,length),bore,Coal);
            g.Pipe(P(x,0,.32f),P(x,0,.78f),bore*1.46f,Iron);
            g.Pipe(P(x,0,.73f),P(x,0,.86f),bore*1.55f,Saffron);
            g.Pipe(P(x,0,length-.21f),P(x,0,length),bore*1.29f,Iron);
            g.Pipe(P(x,0,length),P(x,0,length+.016f),bore*.76f,grade>=15?Arc:Soot);
        }
        return g;
    }
}
}
