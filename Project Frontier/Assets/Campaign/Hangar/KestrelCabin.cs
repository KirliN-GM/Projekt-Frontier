namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// Kestrel 07. The same geometry is used on the pad and by the inspection cameras.
public sealed partial class FrontierShuttle
{
    const string PaintKey="Frontier_Kestrel_Enamel_v1";
    internal readonly struct Enamel
    {
        readonly string pl,en;
        public readonly Color32 Body,Trim,Highlight,Accent;
        public string Name => LocalGameSettings.Text(pl,en);
        public Enamel(string pl,string en,Color32 body,Color32 trim,Color32 highlight,Color32 accent)
        {
            this.pl=pl;this.en=en;Body=body;Trim=trim;Highlight=highlight;Accent=accent;
        }
        // Alpha 251..254 identifies four opaque finishes. Glass, signal lamps,
        // rubber and hot metal stay unpainted, including after several previews.
        public Color32 Apply(Color32 c)=>c.a switch{
            254=>Body,253=>Trim,252=>Highlight,251=>Accent,_=>c
        };
    }

    internal static readonly Enamel[] Paints={
        new("Ratownik","Rescue",new(255,176,40,254),new(206,122,22,253),new(255,202,79,252),new(161,54,42,251)),
        new("Polarny","Polar",new(220,233,238,255),new(69,114,153,255),new(250,248,232,255),new(246,102,39,255)),
        new("Bazalt","Basalt",new(66,78,101,255),new(34,40,61,255),new(111,133,156,255),new(234,76,45,255)),
        new("Karmazyn","Crimson",new(189,44,55,255),new(122,21,50,255),new(247,92,62,255),new(255,224,164,255)),
        new("Laguna","Lagoon",new(34,161,167,255),new(17,89,113,255),new(67,211,191,255),new(249,183,48,255))
    };
    internal static int SavedPaint => ValidPaint(PlayerPrefs.GetInt(PaintKey,0));
    static int ValidPaint(int i)=>i>=0 && i<Paints.Length ? i : 0;
    internal static void SavePaint(int i)
    {
        if(i!=ValidPaint(i) || i==SavedPaint)return;
        PlayerPrefs.SetInt(PaintKey,i);
        PlayerPrefs.Save();
    }
    internal int PaintIndex {get; private set;}
    // Workbench only. In flight the mesh CPU copies are discarded after upload.
    List<(Mesh shape,Color32[] factory)> recolourable;
    readonly List<Color32> painted=new();
    internal void Repaint(int i)
    {
        i=ValidPaint(i);
        if(recolourable==null || i==PaintIndex)return;
        PaintIndex=i;
        var paint=Paints[i];
        foreach(var part in recolourable)
        {
            painted.Clear();
            foreach(var initial in part.factory)painted.Add(paint.Apply(initial));
            part.shape.SetColors(painted);
        }
    }

    sealed partial class Builder
    {
        static readonly Color32
            BlueDial=new(42,149,229,42),AmberDial=new(255,136,35,42),
            Turquoise=new(56,211,180,42),Night=new(10,24,44,42);

        public void PreviewPad()
        {
            // Fixed concentric course markings for the exterior turntable only.
            Tube(P(0,-.179f,0),P(0,-.008f,0),5.58f,5.46f,Carbon,72);
            const int segments=96;
            for(int j=0;j<segments;j++)
            {
                float a=j*2*PI/segments,b=(j+1)*2*PI/segments;
                Vector3 Point(float r,float angle)=>P(r*Sin(angle),-.003f,r*Cos(angle));
                void Arc(float inner,float outer,Color32 tone,float end)
                    =>Face(Point(inner,a),Point(outer,a),Point(outer,end),Point(inner,end),tone);
                Arc(3.82f,3.85f,Slate,b);
                Arc(5.3f,5.34f,Steel,b);
                if(j%8<6)Arc(5.137f,5.193f,Ice,b);
                Arc(4.899f,j%8==0?5.088f:4.971f,j%8==0?Alloy:Steel,a+.012f);
            }
        }

        void Freight()
        {
            // Access portal, deck tracks, uplights and tiedown channels.
            Box(P(0,.82f,-.21f),2.02f,.2f,1.9f,Carbon);
            Box(P(0,2.978f,.54f),1.982f,.11f,3.682f,Slate);
            Box(P(0,2.951f,-1.167f),1.779f,.228f,.151f,Steel);
            Box(P(0,2.902f,-1.257f),.577f,.038f,.03f,Ice);
            for(int i=0;i<8;i++)Box(P(0,.926f,-1.11f+i*.182f),1.052f,.012f,.136f,Steel);
            for(int j=0;j<3;j++)
            {
                float y=1.003f+.14f*j;
                Box(P(0,y-.078f,.324f+.174f*j),1.29f,.161f,.189f,Slate);
                Box(P(0,y,.251f+.174f*j),1.239f,.018f,.033f,Honey);
            }
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(1.02f*s,1.94f,.54f),.202f,2.093f,3.701f,Carbon);
                Box(P(.483f*s,.936f,-.474f),.039f,.013f,1.376f,Ice);
                Box(P(.693f*s,2.772f,-.349f),.256f,.132f,1.497f,Black);
                Box(P(.674f*s,2.697f,-.349f),.054f,.022f,1.389f,Lamp);
                Box(P(.768f*s,1.953f,.499f),.34f,1.927f,.17f,Slate);
                Box(P(.745f*s,2.11f,.405f),.046f,.703f,.039f,Turquoise);
                // Recessed overhead suit lockers, padded doors and rail rungs.
                for(int j=0;j<2;j++)
                {
                    float z=-.751f+.732f*j;
                    Box(P(.789f*s,2.363f,z),.24f,.604f,.701f,Steel);
                    Box(P(.655f*s,2.376f,z),.032f,.477f,.596f,Slate);
                    Box(P(.623f*s,2.446f,z),.048f,.238f,.508f,Carbon);
                    Box(P(.589f*s,2.202f,z),.031f,.036f,.246f,Alloy);
                    if(s<0 && j==0)
                    {
                        Box(P(.584f*s,2.45f,z),.019f,.194f,.092f,Turquoise);
                        Box(P(.572f*s,2.45f,z),.015f,.075f,.232f,Turquoise);
                    }
                    else for(int i=-2;i<=2;i++)
                        Box(P(.592f*s,2.45f,z+i*.08f),.023f,.149f,.034f,i==-2?Honey:Steel,24);
                }
                // The inner edges of the cargo never cross the passenger lane.
                if(s<0)
                {
                    for(int i=0;i<3;i++)
                    {
                        var pod=P(-.733f,1.03f,-.802f+.428f*i);
                        Tube(pod,pod+Y*.767f,.167f,.167f,Porcelain);
                        Tube(pod+Y*.755f,pod+Y*.831f,.167f,.074f,Steel);
                        Tube(pod+Y*.829f,pod+Y*.903f,.067f,.067f,Gold);
                        for(int j=0;j<2;j++)
                            Tube(pod+Y*(.078f+j*.521f),pod+Y*(.13f+j*.521f),.176f,.176f,Carbon);
                        Box(pod+P(.17f,.391f,0),.02f,.147f,.035f,BlueDial);
                    }
                }
                else for(int row=0;row<2;row++)for(int j=0;j<2;j++)
                {
                    var q=P(.751f,1.218f+.481f*row,-.763f+.66f*j);
                    Box(q,.369f,.435f,.61f,Ochre);
                    Box(q-X*.192f,.023f,.332f,.516f,Gold);
                    Box(q+P(-.212f,.051f,0),.031f,.144f,.211f,Carbon);
                    Box(q+P(-.233f,.061f,0),.018f,.035f,.142f,Porcelain);
                    for(int d=-1;d<=1;d+=2)
                        Box(q+Z*(.201f*d),.412f,.449f,.053f,Black);
                }
                Box(P(s*.721f,1.997f,-.374f),.392f,.079f,1.41f,Steel);
                Box(P(s*.721f,.979f,-.374f),.392f,.083f,1.41f,Steel);
            }
            for(int i=0;i<4;i++)
            {
                Box(P(0,2.873f,-.779f+i*.755f),.842f,.056f,.188f,Black);
                Box(P(0,2.837f,-.779f+i*.755f),.54f,.018f,.081f,Lamp);
            }
        }

        void Cockpit()
        {
            // The navigation wall shows a stylised approach chart. It is
            // physically behind the instruments, framed by the bridge pillars.
            Box(P(0,1.216f,1.55f),1.91f,.422f,1.652f,Carbon);
            Box(P(0,2.206f,2.389f),1.886f,1.488f,.058f,Black);
            Box(P(0,2.451f,2.341f),1.827f,.818f,.012f,Night);
            // Segmented limb of the destination world and its atmosphere.
            for(int i=0;i<30;i++)
            {
                float a=i*.06f-.9f,b=a+.06f;
                Vector3 A(float x,float rise) =>P(x,2.527f-.279f*x*x-.095f*x+rise,2.323f);
                Face(P(a,2.037f,2.323f),A(a,-.048f),A(b,-.048f),P(b,2.037f,2.323f),new(21,62,117,42));
                Face(A(a,-.048f),A(a,-.009f),A(b,-.009f),A(b,-.048f),BlueDial);
                Face(A(a,-.009f),A(a,0),A(b,0),A(b,-.009f),Ice);
                if(i%3==0)
                    Line(A(a,-.105f)-Z*.006f,A(b,-.105f)-Z*.006f,.009f,Turquoise);
                float y=2.549f+((i*17)%19)*.0142f;
                if(y>A(a,0).y+.04f)Box(P(a+.027f,y,2.314f),.008f,.008f,.005f,Porcelain);
            }
            Box(P(0,2.739f,2.297f),1.786f,.013f,.02f,Slate);
            for(int i=-7;i<=7;i++)Box(P(i*.093f,2.713f,2.308f),.006f,i%3==0?.032f:.016f,.007f,Ice);
            // Centre stack, paired split displays and dual-control seats.
            Box(P(0,1.735f,2.18f),1.873f,.662f,.365f,Slate);
            Box(P(0,2.072f,2.111f),1.785f,.063f,.357f,Carbon);
            Box(P(0,1.79f,1.79f),.231f,.352f,.598f,Black);
            for(int i=0;i<6;i++)Box(P(0,1.973f,1.563f+.067f*i),.147f,.014f,.037f,i==0?AmberDial:Steel);
            for(int s=-1;s<=1;s+=2)
            {
                float x=.492f*s;
                Line(P(s*.453f,2.851f,2.261f),P(s*.669f,2.072f,2.261f),.047f,Steel);
                Box(P(s*.883f,2.489f,2.111f),.106f,.94f,.153f,Carbon);
                Box(P(s*.883f,2.471f,2.026f),.032f,.315f,.026f,Gold);
                Box(P(s*.293f,2.783f,1.76f),.534f,.089f,.34f,Black);
                for(int i=0;i<5;i++)Box(P(s*(.139f+.081f*i),2.721f,1.76f),.047f,.056f,.068f,i==1?AmberDial:Steel,22);
                Box(P(x,1.965f,1.975f),.633f,.355f,.153f,Black,-19);
                Box(P(x,1.987f,1.89f),.571f,.265f,.023f,Night,-19);
                for(int j=0;j<7;j++)
                {
                    float h=.033f+(j*(s+4)%8)*.02f;
                    Box(P(x+s*(j*.041f-.229f),1.902f+h*.5f,1.829f+.171f*h),.021f,h,.015f,j==3?AmberDial:BlueDial,-19);
                }
                var centre=P(x+s*.137f,1.997f,1.867f);
                for(int k=0;k<12;k++)
                {
                    float a=PI*k/6f;
                    var mark=centre+P(.081f*Cos(a),.081f*Sin(a),.028f*Sin(a));
                    Box(mark,.013f,.013f,.012f,k==0?AmberDial:Turquoise);
                }
                // Hydraulic pedestal, bolstered seat back and a padded harness.
                Tube(P(x,1.4f,1.233f),P(x,1.64f,1.233f),.151f,.117f,Steel);
                Box(P(x,1.62f,1.233f),.439f,.094f,.511f,Black);
                Box(P(x,1.684f,1.233f),.412f,.071f,.472f,Slate);
                Box(P(x,1.88f,1.014f),.464f,.525f,.129f,Steel,-11);
                Box(P(x,1.89f,.953f),.354f,.42f,.094f,Carbon,-11);
                Box(P(x,1.857f,.877f),.188f,.069f,.021f,Ochre,-11);
                Box(P(x,2.208f,.944f),.276f,.185f,.129f,Black,-8);
                for(int d=-1;d<=1;d+=2)
                    Box(P(x+.172f*d,1.91f,.866f),.042f,.381f,.054f,Gold,-11);
                Line(P(x,1.655f,1.642f),P(x,1.907f,1.616f),.047f,Steel);
                Line(P(x-.107f,1.923f,1.623f),P(x+.107f,1.923f,1.623f),.044f,Carbon);
                Box(P(x+s*.086f,1.953f,1.622f),.038f,.028f,.034f,Red);
                Box(P(.896f*s,2.015f,1.323f),.067f,.103f,1.358f,Ochre);
                for(int k=0;k<8;k++)
                    Box(P(.843f*s,2.016f,.821f+.139f*k),.042f,.043f,.088f,k%3==0?Ice:Black);
            }
        }
    }
}
}
