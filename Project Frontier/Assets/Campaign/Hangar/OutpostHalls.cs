namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using static ColonyMesh;

internal static partial class ColonyModel
{
    // One airlock family ties the concrete tower and sheet-metal halls together.
    static void Airlock(ColonyMesh m,float z,float width,float height,Color32 trim)
    {
        const float sill=.24f;
        m.Box(P(0,sill+height*.5f,z),P(width+.32f,height+.22f,.28f),Pitch);
        m.Box(P(0,sill+height*.5f,z-.15f),P(width,height,.07f),Skirt);
        for(int i=1;i<6;i++)
            m.Box(P(0,sill+height*i/6,z-.20f),P(width,.042f,.037f),Iron);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(P(s*(.055f+width*.5f),sill+height*.5f,z-.19f),P(.18f,height+.08f,.24f),trim);
            m.Box(P(s*width*.34f,height+.364f,z-.265f),P(width*.16f,.075f,.05f),Lemon);
        }
        m.Box(P(0,height+.36f,z-.025f),P(width+.53f,.17f,.41f),Iron);
        m.Box(P(0,.27f,z-.51f),P(width+.24f,.078f,.77f),Steel);
        for(int i=0;i<5;i++)
            m.Box(P((i-2)*width*.19f,.32f,z-.67f),P(width*.077f,.018f,.29f),Ocher,Turn(-34));
    }

    static void Dome(ColonyMesh m,float y,float radius,float height,int ribs)
    {
        Vector3 DomePoint(float az,float el)=>Arc(az,Cos(el*Deg2Rad)*radius,y+Sin(el*Deg2Rad)*height);
        for(int j=0;j<5;j++)
        {
            float a=j*16,b=a+16;
            Vector3 p=DomePoint(0,a),q=DomePoint(0,b);
            m.Shell(V(p.y),p.z,q.z,q.y-p.y,Lens,24);
            for(int i=0;i<ribs;i++)
            {
                float az=360f*i/ribs;
                m.Beam(DomePoint(az,a),DomePoint(az,b),.046f,.064f,Petrol);
            }
        }
        m.Drum(V(y+height-.04f),radius*.26f,radius*.21f,.09f,Silver);
        m.Drum(V(y+height+.05f),radius*.13f,radius*.09f,.056f,Aqua);
    }

    static void Headquarters(ColonyMesh m,int level)
    {
        float deck=1.79f+level*.066f;
        float edge=2.49f+level*.028f;
        var trim=level<6?Stone:level<11?Silver:level<16?Bone:Ocher;
        m.Drum(V(.23f),3.61f,3.37f,.33f,Skirt);
        m.Drum(V(.56f),3.34f,2.11f,deck-.56f,Stone);
        m.Drum(V(.48f),3.45f,3.36f,.18f,Iron);
        for(int i=0;i<8;i++)
        {
            float a=i*45+22.5f;
            var q=Turn(a);
            var p=Arc(a,3.94f,.48f);
            var top=Arc(a,2.02f,deck-.045f);
            m.Box(p,P(.91f,.48f,.94f),Iron,q);
            m.Beam(p,top,.97f,.49f,Iron);
            m.Beam(p+V(.23f),top+V(.21f),.76f,.19f,trim);
            m.Beam(p+V(.33f),top+V(.31f),.22f,.056f,i%2==0?Copper:Skirt);
            m.Box(p+q*P(0,-.015f,.484f),P(.56f,.103f,.04f),i%2==0?Torch:Aqua,q);
            if(level>=5)
            {
                var joint=Vector3.Lerp(p,top,.38f);
                m.Box(joint+V(.28f),P(.96f,.37f,.48f),Steel,q);
                m.Box(joint+V(.49f),P(.69f,.064f,.27f),Iron,q);
            }
        }
        Airlock(m,-3.22f,1.66f,1.12f+.016f*level,Orange);
        m.Drum(V(deck-.1f),2.42f,2.30f,.42f,Iron);
        m.Drum(V(deck+.11f),2.36f,edge,.22f,Skirt);
        m.Drum(V(deck+.33f),edge,edge,.19f,trim);
        m.Drum(V(deck+.52f),edge-.21f,edge-.10f,.58f,Lens);
        m.Drum(V(deck+1.10f),edge+.04f,edge,.18f,Silver);
        m.Drum(V(deck+1.28f),edge-.12f,edge-.37f,.16f,Skirt);
        for(int i=0;i<12;i++)
        {
            float a=i*30+15;
            m.Box(Arc(a,edge-.11f,deck+.80f),P(.16f,.68f,.24f),Iron,Turn(a));
            if(i%3==0 || level>=10)
                m.Box(Arc(a-15,edge*.968f,deck+.42f),P(.71f,.083f,.073f),i%3==0?Aqua:Ice,Turn(a-15));
            if(level>=15)
                m.Box(Arc(a,edge-.47f,deck+1.43f),P(.52f,.29f,.43f),trim,Turn(a));
        }
        // Individual shield panels are fitted clockwise from the entrance.
        for(int i=0;i<level;i++)
            m.Stripe(V(deck+1.47f),1.69f,edge-.52f,i%5==4?Orange:Stone,171+i*18,187+i*18,3);
        float y=deck+1.44f;
        m.Drum(V(y),1.67f,1.55f,.29f,Pitch,24);
        m.Drum(V(y+.21f),1.62f,1.62f,.074f,Aqua,24);
        m.Drum(V(y+.29f),1.59f,1.49f,.12f,Silver,24);
        Dome(m,y+.41f,1.42f,.90f+level*.021f,level>=12?8:4);
        for(int s=-1;s<=1;s+=2)
        {
            Vector3 p=Arc(s*53,1.95f,y+.02f);
            float h=(s<0?1.27f:.89f)+level*.032f;
            m.Drum(p,.17f,.11f,.48f,Iron,6);
            m.Pipe(p+V(.36f),p+V(h),.048f,Steel,6);
            m.Drum(p+V(h),.077f,.055f,.121f,Stop,6);
            if(level>=9)m.Box(p+V(.68f),P(.53f,.087f,.09f),Silver);
        }
    }

    static void Freight(ColonyMesh m,Vector3 p,Color32 tint)
    {
        m.Box(p,P(.81f,.81f,1.49f),tint);
        for(int s=-1;s<=1;s+=2)
        {
            m.Box(p+P(0,0,.64f*s),P(.86f,.86f,.12f),Iron);
            m.Box(p+P(.17f*s,.422f,0),P(.043f,.037f,1.32f),Stone);
        }
        m.Box(p+P(0,.04f,-.76f),P(.62f,.44f,.05f),Skirt);
        m.Box(p+P(.14f,.12f,-.804f),P(.21f,.11f,.06f),Bone);
    }

    static void Store(ColonyMesh m,int level)
    {
        float h=1.47f+.034f*level;
        const float half=1.84f;
        // Vaulted roof on truss ribs, with separate eaves, clerestory and crane.
        m.Box(V(.39f),P(4.01f,.31f,4.52f),Skirt);
        m.Box(V(.24f+h*.5f),P(half*2,h,4.28f),Stone);
        h+=.24f;
        Vector3 Roof(int i,float z)=>P(half*Cos(i*PI/8),h+.97f*Sin(i*PI/8),z);
        for(int j=0;j<8;j++)
        {
            var a=Roof(j,-2.14f);var b=Roof(j+1,-2.14f);
            var c=Roof(j+1,2.14f);var d=Roof(j,2.14f);
            m.Quad(a,b,c,d,j==0 || j==7?Copper:Silver);
            m.Triangle(a,P(0,h,-2.14f),b,Stone);
            m.Triangle(d,c,P(0,h,2.14f),Stone);
            for(int rib=0;rib<5;rib++)
            {
                float z=-2.15f+rib*1.075f;
                m.Beam(Roof(j,z),Roof(j+1,z),.13f,.13f,rib%4==0?Orange:Iron);
            }
        }
        for(int s=-1;s<=1;s+=2)
        {
            float x=1.836f*s;
            m.Box(P(x,h-.16f,0),P(.16f,.34f,4.31f),Pitch);
            for(int j=0;j<5;j++)
                m.Box(P(x,.12f+h*.5f,j*1.075f-2.15f),P(.21f,h-.15f,.14f),Steel);
            Freight(m,P(s*2.52f,.66f,-.96f),s>0?Petrol:Copper);
            if(level>=4)Freight(m,P(s*2.52f,.66f,.73f),Stone);
            if(level>=10)Freight(m,P(s*2.52f,1.51f,.73f),s>0?Copper:Petrol);
        }
        Airlock(m,-2.18f,2.66f,h-.36f,Iron);
        m.Box(P(0,h+.34f,-2.16f),P(1.73f,.32f,.11f),Iron);
        m.Box(P(0,h+.345f,-2.227f),P(1.43f,.16f,.04f),Lemon);
        for(int j=0;j<level;j++)
            m.Box(P((j/10-.5f)*.49f,h+.98f,-1.90f+.426f*(j%10)),P(.29f,.11f,.29f),Ocher);
        if(level<7)return;
        float y=h+1.5f;
        for(int s=-1;s<=1;s+=2)
            m.Box(P(s*2.09f,.125f+y*.5f,1.78f),P(.27f,y-.25f,.31f),Ocher);
        m.Box(P(0,y,1.78f),P(5.58f,.39f,.39f),Ocher);
        m.Box(P(0,y,1.56f),P(5.05f,.12f,.09f),Iron);
        if(level>=14)
        {
            m.Box(P(-2.51f,y,1.78f),P(.73f,.61f,.69f),Steel);
            m.Box(P(2.46f,y,1.78f),P(.51f,.52f,.63f),Copper);
            m.Pipe(P(2.46f,y,1.78f),P(2.46f,2.37f,1.78f),.046f,Iron,6);
            m.Box(P(2.46f,2.36f,1.78f),P(.62f,.24f,.38f),Orange);
        }
    }

    static void Foundry(ColonyMesh m,int level)
    {
        float h=1.93f+.041f*level;
        m.Box(V(.48f),P(4.3f,.50f,4.52f),Skirt);
        m.Box(V((h+.37f)/2),P(4.08f,h-.37f,4.17f),Iron);
        m.Box(V(h),P(4.37f,.33f,4.42f),Steel);
        m.Box(V(h+.21f),P(4.16f,.12f,4.21f),Pitch);
        Airlock(m,-2.16f,1.98f,h-.58f,Ocher);
        // Twin hot stacks, external cooling loops and an armoured gun rack.
        for(int s=-1;s<=1;s+=2)
        {
            float x=1.24f*s;
            var shaft=P(x,h+.22f,1.19f);
            float vent=.86f+level*.045f+(s>0?.31f:0);
            m.Drum(shaft,.69f,.49f,vent,Skirt,8);
            m.Drum(shaft+V(vent*.45f),.61f,.61f,.14f,Copper,8);
            m.Drum(shaft+V(vent),.62f,.60f,.18f,Stone,8);
            m.Drum(shaft+V(vent+.18f),.48f,.48f,.035f,Pitch,8);
            m.Drum(shaft+V(vent+.22f),.34f,.34f,0,Torch,8);
            for(int j=0;j<3;j++)
            {
                float z=1.36f-j*1.36f;
                m.Beam(P(s*2.7f,.28f,z),P(s*1.95f,h+.17f,z),.54f,.56f,Stone);
                m.Box(P(s*2.07f,h+.11f,z),P(.55f,.42f,.72f),Orange);
            }
            m.Pipe(P(s*2.61f,.56f,-1.34f),P(s*2.61f,.56f,1.44f),.18f,Red);
            m.Box(P(s*1.71f,h*.58f,-2.16f),P(.53f,h*.77f,.44f),Copper);
            m.Box(P(s*1.71f,h*.58f,-2.403f),P(.26f,h*.38f,.06f),Torch);
            if(level>=5)
            {
                m.Pipe(shaft+V(.27f),P(x,h+.49f,-1.46f),.21f,Copper);
                m.Pipe(P(x,h+.49f,-1.32f),P(x,h+.49f,-1.68f),.25f,Steel);
            }
            if(level>=13)
            {
                m.Box(P(2.74f*s,.98f,.54f),P(.72f,1.47f,1.81f),Iron);
                for(int j=0;j<3;j++)
                    m.Box(P(2.74f*s,1.75f,.07f+j*.52f),P(.60f,.14f,.29f),Ocher);
            }
        }
        m.Box(P(0,h+.43f,-.21f),P(1.46f,.37f,3.54f),Steel);
        m.Box(P(0,h+.63f,-.21f),P(1.27f,.10f,3.38f),Iron);
        for(int i=0;i<level;i++)
            m.Box(P(.31f*(i%2==0?1:-1),h+.71f,-1.73f+.338f*(i/2)),P(.52f,.09f,.18f),
                i%5==4?Torch:Orange);
        if(level>=9)
        {
            m.Box(P(0,h+.48f,-2.03f),P(1.71f,.49f,.43f),Iron);
            for(int j=-1;j<=1;j++)
            {
                var socket=P(j*.52f,h+.49f,-2.19f);
                var bore=socket+P(0,0,-.46f-level*.018f);
                m.Pipe(socket,bore,.164f,Silver);
                m.Pipe(bore,bore+P(0,0,-.10f),.182f,Pitch);
            }
        }
    }

    static float MastHeight(int level)=>3.12f+.054f*level;
    static void Relay(ColonyMesh m,int level)
    {
        float pivot=MastHeight(level);
        float h=pivot-1.42f;
        m.Drum(V(.23f),2.88f,2.52f,.55f,Silver,8);
        m.Drum(V(.78f),2.48f,1.89f,h-.78f,Stone,8);
        m.Drum(V(h-.39f),2.22f,2.19f,.32f,Lens,8);
        m.Drum(V(h-.07f),2.35f,2.27f,.18f,Bone,8);
        m.Drum(V(h+.11f),1.79f,1.79f,.109f,Petrol,16);
        m.Drum(V(h+.22f),1.16f,.73f,.46f,Iron);
        m.Drum(V(h+.68f),.75f,.76f,.14f,Torch);
        m.Drum(V(h+.82f),.79f,.56f,.62f,Silver);
        Airlock(m,-2.38f,1.23f,1.04f,Petrol);
        for(int i=0;i<level;i++)
            m.Stripe(V(h+.245f),1.28f,1.72f,i%5==4?Aqua:Silver,172+i*18,187+i*18,3);
        for(int s=-1;s<=1;s+=2)
        {
            var anchor=P(s*2.35f,.23f,.84f);
            float top=h+(s>0?1.38f:.71f)+level*.028f;
            m.Drum(anchor,.59f,.42f,1.0f,Iron,8);
            m.Drum(anchor+V(.91f),.38f,.26f,.37f,Copper,8);
            m.Pipe(anchor+V(1.22f),anchor+V(top),.074f,Iron,6);
            m.Drum(anchor+V(top),.096f,.074f,.15f,Stop,6);
            for(int i=0;i<level/5;i++)
                m.Box(anchor+V(1.57f+.31f*i),P(.61f,.089f,.13f),Silver);
            if(level>=8)
            {
                var vent=P(s*1.82f,.24f,-1.61f);
                m.Box(vent+V(.51f),P(.87f,1.02f,.91f),Petrol);
                m.Box(vent+V(1.04f),P(.92f,.12f,.96f),Bone);
                m.Box(vent+P(0,.68f,-.473f),P(.54f,.132f,.05f),Ice);
            }
        }
    }

    static void Reflector(ColonyMesh m,int level)
    {
        float radius=1.41f+level*.028f;
        var axis=Quaternion.FromToRotation(Vector3.up,P(0,.74f,.79f));
        Vector3 Bowl(float a,float r)=>axis*Arc(a,r*radius,.61f*r*r);
        Vector3 tip=axis*V(1.20f);
        const int steps=24;
        m.Drum(axis*V(-.30f),.45f,.31f,.36f,Iron,12,axis);
        // Double skin and a folded rim. Both faces are visible during a sweep.
        for(int i=0;i<steps;i++)
        {
            float a=i*15,b=a+15;
            var p=Bowl(a,.13f);var q=Bowl(b,.13f);
            var u=axis*V(.074f);
            for(int j=1;j<=4;j++)
            {
                float r=.13f+.2175f*j;
                var c=Bowl(a,r);var d=Bowl(b,r);
                m.Quad(p,c,d,q,i%6==0?Silver:Bone);
                m.Quad(p-u,q-u,d-u,c-u,Skirt);
                p=c;q=d;
            }
            m.Quad(p-u,q-u,q,p,i<level?Aqua:Orange);
            if(i%3==0)
            {
                m.Beam(Bowl(a,.16f)-u,p-u,.083f,.085f,Steel);
                if(i%6==0)m.Pipe(Bowl(a,.88f),tip,.041f,Iron,5);
            }
        }
        m.Drum(axis*V(1.10f),.23f,.18f,.32f,Orange,8,axis);
        m.Drum(axis*V(1.42f),.14f,.11f,.07f,Aqua,8,axis);
        if(level>=11)
            for(int j=0;j<6;j++)
                m.Pipe(Bowl(j*60,.59f),Bowl(j*60,1),.033f,Petrol,6);
    }

    static void Science(ColonyMesh m,int level)
    {
        float h=1.54f+.041f*level;
        m.Drum(V(.23f),2.57f,2.34f,.49f,Silver);
        m.Drum(V(.72f),2.33f,2.17f,h-.72f,Petrol);
        m.Drum(V(h-.44f),2.33f,2.36f,.35f,Lens);
        m.Drum(V(h-.09f),2.52f,2.37f,.23f,Bone);
        m.Drum(V(h+.14f),2.19f,2.19f,.11f,Iron,24);
        m.Drum(V(h+.25f),1.86f,1.82f,.081f,Highlight,24);
        Dome(m,h+.33f,1.82f,1.32f+.034f*level,level<10?6:12);
        Airlock(m,-2.29f,1.23f,.91f,Silver);
        for(int i=0;i<level;i++)
            m.Stripe(V(h+.27f),1.92f,2.16f,i%5==4?Ice:Petrol,i*18+172,i*18+187,4);
        for(int i=0;i<6;i++)
        {
            float az=i*60+30;
            bool plant=i==1 || i==4 || level>=13;
            var p=Arc(az,plant?2.79f:2.55f,.23f);
            if(plant)
            {
                float top=h*.93f+(i%3==1?.58f:.07f);
                m.Drum(p,.64f,.51f,.46f,Iron,8);
                m.Drum(p+V(.46f),.46f,.46f,top-.46f,Silver);
                m.Drum(p+V(top-.41f),.49f,.49f,.22f,Petrol);
                m.Drum(p+V(top-.20f),.48f,.48f,.066f,Aqua);
                m.Drum(p+V(top),.47f,.32f,.22f,Iron);
                m.Drum(p+V(top+.22f),.24f,.24f,.07f,Highlight);
            }
            else
            {
                m.Box(p+V(.62f),P(.78f,1.24f,1.38f),Silver,Turn(az));
                m.Box(p+V(1.25f),P(.61f,.13f,1.15f),Petrol,Turn(az));
            }
            if(level>=6)
                m.Beam(Arc(az,2.31f,h+.04f),p+V(1.2f),.35f,.21f,Iron);
        }
    }
}
}

