namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class ColonyWorks
{
    internal readonly System.Collections.Generic.List<Vector3> powerLamps=new();
    internal readonly System.Collections.Generic.List<(Vector3 center,int kind,float offset)> millSources=new();

    void PowerLamp(Vector3 foot)
    {
        Box(foot+P(0,.036f,0),.43f,.093f,.43f,MillBlack);
        Box(foot+P(0,.183f,0),.31f,.216f,.31f,new Color32(86,210,232,18));
        Box(foot+P(0,.302f,0),.34f,.053f,.34f,MillFrame);
        Box(foot+P(0,.334f,0),.18f,.016f,.18f,new Color32(86,210,232,18));
        powerLamps.Add(transform.TransformPoint(foot+P(0,.183f,0)));
    }

    // One hull per machine, supplied by the room. Keep every detail inside 3.52 × 2.26 m.
    static float FerrumHeight(int kind) => kind switch
    {
        0=>2.86f, 1=>1.60f, 2=>2.02f, 3=>1.92f,
        4=>2.74f, 5=>1.00f, 6=>1.64f, _=>2.26f
    };

    void FerrumMachine(Vector3 center,int kind,int seed)
    {
        new MillKit(this,center,seed).Build(kind);
        if(kind is 3 or 4 or 6)
            millSources.Add((transform.TransformPoint(center+Vector3.up),kind,PressOffset(center)));
    }

    // UV0 carries a pivot or a drive phase on moving parts. Keep the existing
    // static mesh batch, collision hull and occlusion bounds of each workshop.
    static float PressOffset(Vector3 at)=>Repeat(at.z*.037f+at.x*.013f,1);
    System.Collections.Generic.List<Vector2> drives;
    void Drive(int first,Vector2 command)
    {
        drives??=new(pos.Count+120);
        while(drives.Count<first)drives.Add(Vector2.zero);
        while(drives.Count<pos.Count)drives.Add(command);
    }

    MeshRenderer FinishStation(string id)
    {
        if(drives==null || drives.Count==0)return Finish(id);
        Drive(pos.Count,Vector2.zero);
        var renderer=Finish(id,drives);
        drives.Clear();
        return renderer;
    }

    // The treads disappear under the striped end plates and return beneath
    // the floor. No new gameplay collision or acceleration for the pilot.
    void Conveyor(float z,float x=0)
    {
        millSources.Add((transform.TransformPoint(P(x,.12f,z)),8,0));
        Box(P(x,.032f,z),3.22f,.032f,36.8f,MillBlack);
        for(int s=-1;s<=1;s+=2)
        {
            Box(P(x+s*1.68f,.033f,z),.17f,.035f,37,MillBlack);
            Box(P(x+s*1.68f,.057f,z),.071f,.023f,37,MillRim);
            for(int j=0;j<12;j++)
                Box(P(x+s*1.68f,.066f,z-17.6f+j*3.2f),.31f,.012f,.114f,MillFrame);
            Box(P(x,.067f,z+s*18),3.31f,.044f,.82f,MillFrame);
            for(int j=-4;j<=4;j++)
                Quad(P(x+j*.34f,.092f,z+s*18),P(.12f,0,.32f),P(.08f,0,0),MillYellow);
        }
        for(int j=0;j<72;j++)
        {
            int first=pos.Count;
            float distance=(j+.5f)*.5f;
            var tread=P(x,.058f,z-18+distance);
            Quad(tread,P(0,0,.222f),P(1.53f,0,0),j%3==0?Steel:MillFrame);
            Quad(tread+P(0,.006f,.194f),P(0,0,.022f),P(1.51f,0,0),MillRim);
            for(int s=-1;s<=1;s+=2)
            {
                Quad(tread+P(s*1.36f,.007f,0),P(0,0,.128f),P(.094f,0,0),j%6==0?MillLamp:MillBlack);
                if(j%6==0)Quad(tread+P(s*.38f,.008f,0),P(0,0,.064f),P(.38f,0,-s*.13f),MillYellow);
            }
            Drive(first,new Vector2(distance,-2));
        }
    }

    // All parts share the sector's mesh. Low alpha selects unlit panels in HeliosAlloy.
    readonly struct MillKit
    {
        static readonly Color32
            Tar=new(26,31,37,255), Iron=new(53,61,68,255), Gunmetal=new(83,94,99,255),
            Nickel=new(142,150,147,255), Ivory=new(219,219,192,255),
            Ochre=new(167,101,28,255), Yellow=new(236,161,34,255), Copper=new(165,90,54,255),
            Glass=new(19,52,59,255), Cyan=new(62,157,191,34), Mint=new(48,165,119,34),
            Amber=new(214,104,28,34), Ember=new(176,46,16,34), Core=new(241,171,75,34);

        readonly ColonyWorks site;
        readonly Vector3 origin;
        readonly int dir,variant;
        readonly Color32 led;
        public MillKit(ColonyWorks site,Vector3 center,int seed)
        {
            this.site=site;
            origin=center;
            dir=(seed&1)==0?1:-1;
            variant=(seed>>1)&7;
            led=(seed&4)==0?Cyan:Mint;
        }
        Vector3 At(float x,float y,float z)=>origin+P(dir*x,y,dir*z);
        void Part(float x,float y,float z,float w,float h,float d,Color32 paint,float tilt=0)
            =>site.Box(At(x,y,z),w,h,d,paint,tilt*dir);
        void Top(float x,float y,float z,float w,float d,Color32 paint)
            =>site.Quad(At(x,y,z),P(0,0,d*.5f),P(w*.5f,0,0),paint);
        void Panel(float x,float y,float z,float w,float h,Color32 paint,int side=-1)
            =>site.Quad(At(x,y,z),P(side*dir*w*.5f,0,0),P(0,h*.5f,0),paint);

        // Octagonal jacket and two plates. Axial drums face both ends of the aisle.
        void Drum(float x,float y,float z,float radius,float length,Color32 shell,Color32 cap,bool axial=false)
        {
            Vector3 p=At(x,y,z);
            Vector3 axis=axial?Vector3.forward:Vector3.up;
            Vector3 u=Vector3.right*radius, v=Vector3.Cross(axis,u);
            Vector3 half=axis*(length*.5f);
            Vector3 a=u;
            for(int i=1;i<=8;i++)
            {
                float t=i*PI/4;
                Vector3 b=i==8?u:u*Cos(t)+v*Sin(t);
                site.Quad(p+(a+b)*.5f,(b-a)*.5f,half,shell);
                a=b;
            }
            for(int sign=-1;sign<=1;sign+=2)
            {
                int first=site.pos.Count;
                for(int i=0;i<8;i++)
                {
                    float t=i*sign*PI/4;
                    site.pos.Add(p+sign*half+u*Cos(t)+v*Sin(t));
                    site.normals.Add(axis*sign);
                    site.colors.Add(cap);
                    if(i<2)continue;
                    site.indices.Add(first);site.indices.Add(first+i-1);site.indices.Add(first+i);
                }
            }
        }

        public void Build(int kind)
        {
            float h=FerrumHeight(kind);
            Part(0,.07f,0,3.48f,.14f,2.22f,Tar);
            switch(kind)
            {
                case 0: Boilers(h);break;
                case 1: Control(h);break;
                case 2: Freight(h);break;
                case 3: Turbines(h);break;
                case 4: Press(h);break;
                case 5: Mess(h);break;
                case 6: Ladle(h);break;
                default: Racks(h);break;
            }
        }

        void Boilers(float h)
        {
            Part(0,.24f,.77f,3.26f,.22f,.46f,Gunmetal);
            for(int i=-1;i<=1;i++)
            {
                float x=i*1.1f;
                Drum(x,1.26f,-.2f,.50f,2.24f,Iron,Tar);
                Drum(x,.40f,-.2f,.54f,.17f,Gunmetal,Nickel);
                Drum(x,2.17f,-.2f,.54f,.14f,Gunmetal,Nickel);
                Drum(x,2.42f,-.2f,.37f,.12f,Copper,Iron);
                Part(x,2.57f,-.2f,.24f,.24f,.25f,Nickel);
                Part(x,1.51f,.78f,.24f,2.36f,.25f,Copper);
                Drum(x,h-.16f,.29f,.16f,1.32f,Gunmetal,Iron,true);
                // Pressure gauge and narrow illuminated level tube.
                Drum(x,1.85f,-.81f,.202f,.40f,Nickel,Ivory,true);
                Part(x,1.85f,-1.02f,.031f,.27f,.019f,Tar,(variant+i)*23);
                Part(x,1.06f,-.72f,.19f,.9f,.13f,Tar);
                float level=.28f+.14f*((variant+i+1)%4);
                Panel(x,.70f+level*.5f,-.79f,.068f,level,i==0?Amber:led);
            }
        }

        void Control(float h)
        {
            Part(0,.49f,0,3.05f,.70f,1.75f,Gunmetal);
            Part(0,.87f,0,3.44f,.14f,2.08f,Nickel);
            Part(0,.96f,0,3.35f,.04f,2.01f,Iron);
            Part(0,1.20f,.75f,3.30f,.50f,.35f,Gunmetal);
            for(int i=-1;i<=1;i++)
            {
                float x=1.09f*i;
                Part(x,h-.30f,.49f,1.05f,.60f,.23f,Tar);
                Panel(x,1.30f,.37f,.94f,.48f,Glass);
                Panel(x,1.48f,.36f,.84f,.025f,i==0?Amber:led);
                for(int k=0;k<8;k++)
                {
                    float bar=.045f+.22f*Abs(Sin(variant+i+k*1.2f));
                    Panel(x+(k-3.5f)*.10f,1.10f+bar*.5f,.36f,.058f,bar,led);
                }
                Panel(x,.52f,.88f,.76f,.40f,Iron,1);
                for(int k=0;k<4;k++)Panel(x,.39f+k*.08f,.89f,.63f,.042f,Tar,1);
            }
            // Inset plan of the production line, flanked by operator keyboards.
            Top(0,.985f,-.29f,1.40f,1.16f,Glass);
            for(int sign=-1;sign<=1;sign+=2)
            {
                Top(sign*.54f,.99f,sign*.29f,.062f,.48f,led);
                Top(sign*.27f,.99f,sign*.51f,.58f,.068f,led);
                Top(sign*.54f,.994f,sign*.09f,.12f,.12f,Amber);
                Top(sign*1.16f,.985f,-.47f,.76f,.63f,Tar);
                for(int row=0;row<5;row++)
                    Top(sign*1.16f,.99f,-.68f+row*.1f,.65f,.067f,row==4?Nickel:Gunmetal);
                for(int key=0;key<4;key++)
                    Part(sign*(.90f+key*.18f),.99f,.09f,.12f,.05f,.13f,key==variant%4?Amber:Tar);
            }
        }

        void Freight(float h)
        {
            float rise=(h-.14f)*.5f;
            for(int row=0;row<2;row++)
            for(int col=0;col<2;col++)
            {
                float x=col==0?-.85f:.85f, y=.14f+rise*(row+.5f);
                Part(x,y,0,1.62f,rise-.06f,1.98f,(variant+row+col)%3==0?Ochre:Yellow);
                Part(x,y+.32f,0,1.65f,.075f,2.02f,Iron);
                Part(x,y-.36f,0,1.65f,.12f,2.02f,Gunmetal);
                for(int sign=-1;sign<=1;sign+=2)
                {
                    Part(x+.54f*sign,y,0,.14f,rise,2.09f,Tar);
                    Part(x+.54f*sign,y+.06f,-1.06f,.20f,.18f,.055f,Nickel);
                    Panel(x,y+.05f,sign*.997f,.46f,.23f,Ivory,sign);
                    Panel(x-.08f,y+.05f,sign*1.002f,.21f,.14f,Iron,sign);
                }
                if(row==1)
                {
                    Top(x,h-.025f,0,.75f,.49f,Iron);
                    for(int i=-1;i<=1;i++)Top(x+i*.18f,h-.02f,0,.085f,.32f,Yellow);
                }
            }
        }

        void Turbines(float h)
        {
            Part(0,.28f,0,3.35f,.28f,1.71f,Gunmetal);
            float y=h-.79f;
            for(int sign=-1;sign<=1;sign+=2)
            {
                float x=.84f*sign;
                Drum(x,y,0,.72f,1.88f,Iron,Tar,true);
                for(int end=-1;end<=1;end+=2)
                {
                    Drum(x,y,.77f*end,.79f,.24f,Gunmetal,Nickel,true);
                    Drum(x,y,.57f*end,.74f,.088f,Cyan,Cyan,true);
                    Drum(x,y,.95f*end,.62f,.10f,Nickel,Tar,true);
                    int first=site.pos.Count;
                    for(int i=0;i<8;i++)
                    {
                        float a=i*45+variant*9;
                        Part(x+.36f*Cos(a*Deg2Rad),y+.36f*Sin(a*Deg2Rad),1.032f*end,
                            .38f,.127f,.056f,i==0?Yellow:Gunmetal,a+23);
                    }
                    var pivot=At(x,y,0);
                    site.Drive(first,new Vector2(pivot.x,-10f-pivot.y));
                    Drum(x,y,1.04f*end,.19f,.17f,Iron,Cyan,true);
                }
            }
        }

        void Press(float h)
        {
            Part(0,.40f,0,3.36f,.52f,1.93f,Ochre);
            Part(0,.70f,0,3.40f,.13f,2.06f,Gunmetal);
            Part(0,.83f,0,1.72f,.13f,1.37f,Nickel);
            Part(0,.93f,0,1.08f,.08f,.86f,Copper);
            for(int sign=-1;sign<=1;sign+=2)
            {
                Part(sign*1.35f,1.53f,0,.49f,1.55f,1.51f,Iron);
                Part(sign*1.35f,1.56f,0,.30f,1.65f,1.62f,Yellow);
                Drum(sign*.98f,1.53f,0,.096f,1.54f,Nickel,Tar);
                Drum(sign*.57f,2.18f,0,.31f,.29f,Iron,Iron);
                for(int bolt=-1;bolt<=1;bolt+=2)
                    Part(sign*1.36f,2.42f,bolt*.99f,.13f,.13f,.08f,Nickel,45);
            }
            int first=site.pos.Count;
            for(int s=-1;s<=1;s+=2)Drum(s*.57f,2.22f,0,.24f,.95f,Nickel,Iron);
            Part(0,1.66f,0,2.16f,.19f,1.40f,Gunmetal);
            Part(0,1.47f,0,1.28f,.19f,1.06f,Iron);
            for(int s=-1;s<=1;s+=2)Panel(0,1.66f,s*.71f,1.73f,.089f,Yellow,s);
            site.Drive(first,new Vector2(PressOffset(origin),-1));
            Part(0,2.42f,0,3.45f,.40f,1.93f,Yellow);
            Part(0,h-.064f,0,2.29f,.112f,1.40f,Iron);
            for(int i=-5;i<=5;i++)
            {
                Part(i*.208f,2.42f,0,.105f,.33f,1.95f,Tar,-26);
                Top(i*.18f,h,0,.09f,1.10f,Tar);
            }
            Part(1.34f,1.29f,-.89f,.54f,.56f,.24f,Gunmetal);
            Panel(1.34f,1.38f,-1.02f,.41f,.21f,Glass);
            Panel(1.34f,1.41f,-1.03f,.32f,.043f,led);
            Part(1.24f,1.13f,-1.04f,.13f,.13f,.08f,Amber);
        }

        void Mess(float h)
        {
            Part(0,.23f,0,3.20f,.18f,.31f,Iron);
            for(int i=-1;i<=1;i++)
            {
                float x=1.11f*i;
                Part(x,.29f,0,.15f,.14f,1.81f,Gunmetal);
                Part(x,.56f,0,.25f,.67f,.46f,Gunmetal);
                for(int sign=-1;sign<=1;sign+=2)
                {
                    Part(x,.44f,sign*.84f,.14f,.22f,.13f,Nickel);
                    Drum(x,.59f,sign*.84f,.27f,.11f,Iron,Ochre);
                }
            }
            Part(0,.88f,0,3.43f,.12f,1.08f,Nickel);
            Part(0,.945f,0,3.33f,.03f,1.00f,Gunmetal);
            for(int i=-1;i<=1;i++)
            {
                float x=i*1.07f;
                site.SalvageBlock(At(x,.98f,.062f),.59f,h-.96f,.37f,(i-1)*8,Tar);
                Drum(x+.40f,.98f,-.29f,.086f,.04f,Nickel,Ivory);
            }
        }

        void Ladle(float h)
        {
            Part(0,.24f,0,3.33f,.20f,1.99f,Gunmetal);
            Drum(0,.84f,0,.90f,1.06f,Iron,Tar);
            Drum(0,.57f,0,.95f,.16f,Copper,Iron);
            Drum(0,1.36f,0,1.04f,.25f,Gunmetal,Copper);
            Drum(0,1.49f,0,.88f,.055f,Iron,Ember);
            Drum(0,1.52f,0,.73f,.02f,Ember,Amber);
            Drum(.09f,1.53f,-.04f,.47f,.018f,Amber,Core);
            for(int sign=-1;sign<=1;sign+=2)
            {
                Part(sign*1.32f,.86f,0,.59f,1.07f,1.38f,Ochre);
                Part(sign*1.13f,1.08f,0,.63f,.36f,.39f,Nickel);
                Part(sign*1.34f,h-.14f,0,.66f,.26f,1.48f,Iron);
                for(int i=-2;i<=2;i++)
                    Top(sign*1.34f,h,i*.23f,.42f,.093f,i==0?Ember:Gunmetal);
                Panel(sign*1.32f,.82f,-.70f,.42f,.57f,Tar);
                for(int i=0;i<4;i++)Panel(sign*1.32f,.65f+i*.11f,-.71f,.28f,.054f,Amber);
            }
        }

        void Racks(float h)
        {
            Part(0,.22f,0,3.39f,.16f,1.94f,Gunmetal);
            for(int i=-1;i<=1;i++)
            {
                float x=i*1.12f;
                Part(x,1.22f,0,1.08f,1.88f,1.72f,Iron);
                Part(x,h-.079f,0,1.10f,.14f,1.89f,Gunmetal);
                for(int sign=-1;sign<=1;sign+=2)
                {
                    Part(x+.47f*sign,1.21f,0,.064f,1.80f,1.91f,Nickel);
                    Panel(x,1.21f,sign*.87f,.88f,1.76f,Tar,sign);
                    for(int row=0;row<8;row++)
                    {
                        float y=.46f+.216f*row;
                        Panel(x,y,sign*.88f,.80f,.17f,Iron,sign);
                        Panel(x-.07f,y,sign*.89f,.51f,.057f,Tar,sign);
                        Panel(x+.30f,y,sign*.89f,.064f,.052f,(row+i+variant)%5==0?Amber:led,sign);
                    }
                }
                for(int k=-3;k<=3;k++)Top(x,h,k*.211f,.77f,.103f,Tar);
            }
        }
    }
}
}
