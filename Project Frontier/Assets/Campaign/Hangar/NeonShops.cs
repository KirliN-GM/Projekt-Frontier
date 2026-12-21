namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class ColonyWorks
{
    // One static mesh per address. The shop faces the road on both sides of
    // the block. The agent grid only sees the shop, counter and solid props.
    void NeonShop(Vector3 at,int kind,int seed) => new NS(this,at,seed).Build(kind);

    readonly struct NS
    {
        readonly ColonyWorks site;
        readonly Vector3 origin;
        readonly int face,seed;
        static readonly Color32
            Ink=new(22,28,49,255), Casing=new(47,57,90,255), Frame=new(76,88,122,255),
            Lip=new(131,144,167,255), Pewter=new(159,164,188,110), Hose=new(43,54,78,110),
            Copper=new(165,85,61,110), Cream=new(210,205,172,255), Rust=new(130,53,56,255),
            Glass=new(29,48,81,165), Port=new(30,104,144,80), Gold=new(255,172,57,38),
            Cyan=new(42,206,255,38), Pink=new(251,42,160,38), Ice=new(157,243,255,38),
            Mint=new(43,239,164,38), Violet=new(165,94,255,38), Red=new(255,52,76,38),
            Shade=new(0,0,0,147);

        public NS(ColonyWorks site,Vector3 at,int seed)
        {
            this.site=site;
            origin=at;
            face=at.x<0?1:-1;
            this.seed=seed;
        }

        // Local +z points to the main street. The basis is rotated rather
        // than mirrored so the signs read the same from either pavement.
        Vector3 Dir(Vector3 p)=>P(face*p.z,p.y,-face*p.x);
        Vector3 At(float x,float y,float z)=>origin+P(face*z,y,-face*x);
        void Facet(Vector3 center,Vector3 span,Vector3 rise,Color32 tint)
            =>site.Quad(origin+Dir(center),Dir(span),Dir(rise),tint);
        void Block(float x,float y,float z,float w,float h,float d,Color32 c)
            =>site.Box(At(x,y,z),d,h,w,c);
        void Body(float x,float y,float z,float w,float h,float d)
            =>site.Solid(At(x,y,z),P(d,h,w),"Neon | street furniture");
        void Spill(float x,float z,float rx,float rz,Color32 c)
            =>site.FerrumPool(At(x,0,z),P(rz,0,rx),c);
        void Panel(float x,float y,float z,float w,float h,Color32 c)
            =>Facet(P(x,y,z),P(w*.5f,0,0),P(0,h*.5f,0),c);
        void Top(float x,float y,float z,float w,float d,Color32 c)
            =>Facet(P(x,y,z),P(0,0,d*.5f),P(w*.5f,0,0),c);

        // A chamfered plinth, eight side faces and a closed top. The dark
        // joint under the lid is also visible from close to ground level.
        void Hull(float y,float z,float w,float h,float d,float bevel,Color32 c)
        {
            float x=w*.5f,b=d*.5f,r=bevel;
            Panel(0,y,z+b,w-2*r,h,c);
            Facet(P(0,y,z-b),P(-x+r,0,0),P(0,h*.5f,0),c);
            for(int s=-1;s<=1;s+=2)
            {
                Facet(P(s*x,y,z),P(0,0,s*(r-b)),P(0,h*.5f,0),c);
                for(int t=-1;t<=1;t+=2)
                {
                    Vector3 middle=P(s*(x-r*.5f),y,z+t*(b-r*.5f));
                    Facet(middle,P(t*r*.5f,0,-s*r*.5f),P(0,h*.5f,0),c);
                    // The square corner is cut along a diagonal.
                    var a=P(s*(x-r),y+h*.5f,z+t*(b-r));
                    var u=P(s*r,0,0);
                    var v=P(0,0,t*r);
                    Triangle(a,a+u,a+v,s*t<0,c);
                }
            }
            Top(0,y+h*.5f,z,w-2*r,d,c);
            for(int s=-1;s<=1;s+=2)Top(s*(x-r*.5f),y+h*.5f,z,r,d-2*r,c);
        }

        void Triangle(Vector3 a,Vector3 b,Vector3 c,bool forward,Color32 tint)
        {
            if(!forward)(b,c)=(c,b);
            var normal=Dir(Vector3.Cross(b-a,c-a)).normalized;
            int k=site.pos.Count;
            site.pos.Add(origin+Dir(a));site.pos.Add(origin+Dir(b));site.pos.Add(origin+Dir(c));
            for(int j=0;j<3;j++)
            {
                site.indices.Add(k+j);
                site.normals.Add(normal);
                site.colors.Add(tint);
            }
        }

        // Cap only the exposed end. Hoses and collars join other geometry.
        void Pipe(Vector3 a,Vector3 b,float radius,Color32 c,int count=7,bool cap=false)
        {
            var half=(b-a)*.5f;
            var axis=half.normalized;
            var u=Vector3.Cross(axis,Abs(axis.y)>.9f?Vector3.forward:Vector3.up).normalized*radius;
            var v=Vector3.Cross(axis,u);
            var last=u;
            for(int i=1;i<=count;i++)
            {
                float t=2*PI*i/count;
                var next=i==count?u:u*Cos(t)+v*Sin(t);
                Facet((a+b+last+next)*.5f,(next-last)*.5f,half,c);
                if(cap)Triangle(b,b+last,b+next,true,c);
                last=next;
            }
        }
        void Post(float x,float y,float z,float radius,float height,Color32 c,int n=10,bool cap=true)
            =>Pipe(P(x,y,z),P(x,y+height,z),radius,c,n,cap);

        // Lean the sign over the entrance so its face is legible both from
        // the raised walkway and from the shopfront. Use actual glyph strokes.
        static readonly Vector3 Rise=new(0,.8f,-.6f),Out=new(0,.6f,.8f);
        void Stroke(Vector3 o,float x,float y,float u,float v,float width,Color32 c)
        {
            var a=o+P(x,0,0)+Rise*y;
            var b=o+P(u,0,0)+Rise*v;
            Facet((a+b)*.5f,(b-a)*.5f,Vector3.Cross(Out,b-a).normalized*(width*.5f),c);
        }
        void Sign(Vector3 at,float w,float h,Color32 glass)
        {
            Facet(at,Vector3.right*(w*.5f),Rise*(h*.5f),glass);
            for(int s=-1;s<=1;s+=2)
            {
                Facet(at+Rise*(s*(h*.5f+.04f)),Vector3.right*(w*.5f+.08f),Rise*.04f,Ink);
                Facet(at+P(s*(w*.5f+.04f),0,0),P(.04f,0,0),Rise*(h*.5f),Frame);
                Facet(at+P(s*(w*.5f+.08f),0,0)-Out*.105f,-s*Out*.105f,Rise*(h*.5f+.08f),Casing);
                Facet(at+Rise*(s*(h*.5f+.08f))-Out*.105f,P(w*.5f+.08f,0,0),-s*Out*.105f,Hose);
            }
            Facet(at-Out*.21f,P(-w*.5f-.08f,0,0),Rise*(h*.5f+.08f),Ink);
        }
        void Billboards(float y,float z)
        {
            for(int i=0;i<4;i++)
            {
                var o=P((1.5f-i)*1.71f,y,z);
                Sign(o,1.52f,1.22f,new Color32(246,36,149,140));
                o+=Out*.017f;
                Stroke(o,-.54f,-.48f,.54f,-.48f,.035f,Pink);
                Stroke(o,-.56f,.5f,-.56f,.16f,.043f,Ice);
                // A custom block alphabet. Cut a dark shape out of the lit panel.
                var ink=new Color32(83,19,75,255);
                float flip=i%2==0?1:-1;
                Stroke(o,.43f,.35f*flip,.15f,-.31f*flip,.16f,ink);
                Stroke(o,.19f,-.26f*flip,-.39f,(i<2?-.26f:.24f)*flip,.15f,ink);
                Stroke(o,-.1f,.33f*flip,-.45f,(i==0?-.3f:.08f)*flip,.18f,ink);
                if(i==1||i==2)Stroke(o,.48f,.06f,-.4f,.06f,.095f,ink);
                else Stroke(o,-.31f,-.3f,-.53f,-.3f,.11f,ink);
            }
        }

        // The silhouette should identify an address from the overhead camera.
        // The street-side gutter and strips of reflected light stay common.
        void Rooftop(float y,float z,Color32 light,int kind)
        {
            int s=((seed+seed/4)&1)==0?1:-1;
            for(int j=-1;j<=1;j+=2)
            {
                Top(3.79f*j,y,z,.082f,3.54f,light);
                Top(j*2.45f,y+.005f,z+.94f,.95f,.054f,light);
            }
            if(kind==1)
            {
                // Twin fume extractors and the segmented kitchen flue.
                for(int j=-1;j<=1;j+=2)
                {
                    float a=1.89f*j, h=.84f+.18f*j*s;
                    Block(a,y+.165f,z,2.4f,.33f,2.54f,Rust);
                    Post(a,y+.321f,z,.893f,h,Hose,14);
                    Post(a,y+.32f+h,z,.933f,.11f,Copper,14);
                    Post(a,y+.427f+h,z,.756f,.03f,Ink,14);
                    for(int i=-3;i<=3;i++)
                        Top(a+i*.177f,y+.471f+h,z,.056f,2*Sqrt(.50f-i*i*.032f),Frame);
                    for(int i=1;i<=2;i++)
                        Pipe(P(a,y+.354f,z-.19f*i),P(0,y+.354f,z-.19f*i),.093f,Pewter);
                }
                return;
            }
            if(kind==2||kind==6)
            {
                // The café has a patch panel with power cables laid loose.
                // The taller garage carries two banks of service louvers.
                float depth=kind==6?4.7f:2.41f;
                for(int j=-1;j<=1;j+=2)
                {
                    float a=1.76f*j;
                    if(kind==2 && j==s)
                    {
                        for(int i=0;i<3;i++)
                        {
                            float offset=.25f*i;
                            Vector3 last=P(a+.07f*i,y+.252f,z);
                            for(int k=1;k<=8;k++)
                            {
                                float t=k*PI/6;
                                var next=P(a+.96f*Sin(t)+offset,y+.235f-.018f*k,z+1.31f*Cos(t)-offset);
                                Pipe(last,next,.05f,i==0?Copper:Hose,5);
                                last=next;
                            }
                        }
                        Block(a,y+.212f,z,.99f,.42f,1.08f,Ink);
                        Top(a,y+.429f,z,.78f,.81f,Frame);
                        Top(a,y+.443f,z-.19f,.44f,.13f,Cyan);
                    }
                    else
                    {
                        Block(a,y+.175f,z,2.88f,.35f,depth,Frame);
                        Top(a,y+.353f,z,2.63f,depth-.22f,Ink);
                        for(int i=-6;i<=6;i++)
                            Facet(P(a,y+.428f,z+depth*i*.066f),P(0,-.029f,depth*.018f),P(1.23f,0,0),Lip);
                        for(int i=-1;i<=1;i+=2)
                            Block(a+1.316f*i,y+.445f,z,.052f,.21f,depth-.156f,Hose);
                    }
                }
                return;
            }
            if(kind==5)
            {
                // Glazed seed beds with a metal frame and a green grow light.
                for(int j=-1;j<=1;j+=2)
                {
                    float a=1.73f*j;
                    Block(a,y+.21f,z,3.12f,.42f,3.7f,Ink);
                    Block(a,y+.432f,z,2.97f,.057f,3.52f,Mint);
                    Block(a,y+.643f,z,2.88f,.38f,3.46f,new Color32(27,124,103,80));
                    for(int i=-3;i<=3;i++)
                        Block(a,y+.844f,z+i*.549f,2.91f,.062f,.077f,Lip);
                    for(int i=-2;i<=2;i++)
                        Block(a+i*.693f,y+.861f,z,.052f,.09f,3.44f,Hose);
                }
                return;
            }
            // Cooling fan, slotted heat sink and offset conduits.
            float x=1.65f*s;
            Block(x,y+.13f,z,2.4f,.26f,2.37f,Ink);
            Post(x,y+.25f,z,1.06f,.13f,Frame,16);
            Post(x,y+.38f,z,.92f,.025f,Ink,16);
            for(int i=0;i<8;i++)
            {
                float a=i*PI/4+seed;
                var blade=P(Cos(a),0,Sin(a));
                var side=Vector3.Cross(blade,Vector3.up);
                Facet(P(x,y+.416f,z)+blade*.504f,side*.126f,blade*.311f+side*.104f,Frame);
            }
            Post(x,y+.406f,z,.249f,.089f,Pewter,10);
            for(int j=-4;j<=4;j++)
                Top(x+j*.197f,y+.51f,z,.035f,2*Sqrt(.932f-j*j*.039f),Hose);
            if(kind==7)
            {
                Post(-x,y,z,1.211f,.34f,Ink,16);
                Post(-x,y+.34f,z,1.06f,.06f,Violet,16);
                Post(-x,y+.397f,z,.944f,.12f,Glass,16);
                Post(-x,y+.518f,z,.324f,.039f,Pink,12);
            }
            else
            {
                Block(-x,y+.24f,z,2.02f,.48f,1.72f,Frame);
                Top(-x,y+.487f,z,1.78f,1.51f,Ink);
                for(int j=-5;j<=5;j++)Block(-x+j*.155f,y+.55f,z,.062f,.15f,1.39f,Lip);
                Top(-x,y+.507f,z+.79f,1.17f,.046f,light);
            }
            if(kind==4)
            {
                Post(0,y, z-.12f,.36f,.61f,Frame);
                Post(0,y+.6f,z-.12f,.114f,1.93f,Hose);
                for(int i=0;i<4;i++)
                {
                    Block(0,y+.95f+.37f*i,z-.12f,1.36f-i*.24f,.078f,.195f,Lip);
                    Post(0,y+1.055f+.37f*i,z-.12f,.125f,.05f,Cyan,8,false);
                }
                Post(0,y+2.53f,z-.12f,.104f,.114f,Red);
            }
            for(int j=0;j<2;j++)
            {
                float a=z-1.42f-.27f*j;
                Pipe(P(-x,y+.17f,a),P(x,y+.17f,a),.11f,j==0?Hose:Copper);
                for(int k=-1;k<=1;k+=2)
                    Pipe(P(x*k,y+.17f,a-.057f),P(x*k,y+.17f,z),.11f,j==0?Hose:Copper);
                Block(0,y+.169f,a,.12f,.33f,.281f,Frame);
            }
        }

        void Terminal(float x,float z,Color32 screen)
        {
            Block(x,1.16f,z,1.38f,2.32f,.92f,Ink);
            Block(x,2.34f,z,1.5f,.14f,1.01f,Frame);
            Panel(x,1.52f,z+.465f,1.19f,1.39f,screen);
            Panel(x,1.99f,z+.478f,.94f,.18f,Ice);
            for(int i=0;i<6;i++)
            {
                float width=.38f+.124f*((seed+i*3)%5);
                Panel(x+.47f-width*.5f,1.73f-i*.11f,z+.483f,width,.047f,i==0?Cyan:Port);
            }
            Panel(x,1.015f,z+.484f,.71f,.083f,Ice);
            Block(x,.832f,z+.506f,1.21f,.083f,.319f,Lip);
            Panel(x,.46f,z+.465f,.87f,.34f,Frame);
            Panel(x,.48f,z+.473f,.75f,.2f,Glass);
            for(int s=-1;s<=1;s+=2)Block(x+s*.665f,1.44f,z+.474f,.06f,1.69f,.036f,Cyan);
            Body(x,1.2f,z,1.38f,2.4f,.96f);
            Spill(x,z+.69f,1.82f,1.89f,new Color32(1,34,73,0));
        }

        // Removable fascias above the signs and keyed service boxes on the
        // two side grilles. Their trim is part of the existing shop mesh.
        void RoofAccess(int kind,float h,float front,Color32 lamp)
        {
            float z=front-.642f;
            float d=kind==6?.452f:kind==5?.61f:.814f;
            for(int i=-2;i<=2;i++)
            {
                float x=i*1.351f;
                Top(x,h+.026f,z,1.34f,d,Ink);
                Top(x,h+.034f,z,1.282f,d-.067f,Frame);
                for(int s=-1;s<=1;s+=2)
                {
                    Top(x+s*.543f,h+.044f,z,.081f,.081f,Ink);
                    Top(x+s*.543f,h+.05f,z,.044f,.044f,Pewter);
                }
                if(((seed+i)&1)==0)
                    for(int j=-4;j<=4;j++)
                        Top(x+j*.097f,h+.046f,z,.058f,d*.68f,Ink);
                else
                {
                    Top(x,h+.042f,z,.669f,.134f,Ink);
                    Top(x,h+.049f,z,.478f,.034f,lamp);
                }
            }
            for(int s=-1;s<=1;s+=2)
            {
                float end=front-1.42f, y=h*.435f;
                Block(s*4.023f,y,end,.27f,1.034f,.753f,Hose);
                Block(s*4.153f,y,end,.086f,.915f,.646f,Frame);
                Vector3 side=P(0,0,-s);
                Facet(P(s*4.202f,y+.174f,end),side*.216f,P(0,.162f,0),Glass);
                for(int k=0;k<4;k++)
                {
                    float a=end-.13f+.09f*k;
                    Facet(P(s*4.213f,y+.172f,a),side*.026f,P(0,.087f,0),k==0?lamp:Cyan);
                    Facet(P(s*4.207f,y-.103f-k*.077f,end),side*.211f,P(0,.017f,0),Ink);
                }
                // A fixed cable tray descends beside the access panel.
                for(int k=0;k<2;k++)
                {
                    float a=end-.08f+.16f*k;
                    Pipe(P(s*4.057f,y+.45f,a),P(s*4.057f,h-.29f,a),.055f,k==0?Copper:Hose,5);
                }
                Block(4.047f*s,h-.735f,end,.176f,.102f,.421f,Lip);
                for(int j=-1;j<=1;j+=2)
                {
                    Block(s*3.989f,h*.469f,(front-3.99f)*.5f+j*.52f,.092f,h*.594f,.068f,Casing);
                    Top(s*3.807f,h+.028f,(front-3.99f)*.5f+j*1.456f,.337f,.175f,Ink);
                    Top(s*3.807f,h+.034f,(front-3.99f)*.5f+j*1.456f,.231f,.092f,Lip);
                }
                Facet(P(3.876f*s,.413f,(front-3.99f)*.5f),side*1.506f,P(0,.019f,0),Lip);
            }
        }

        void Shell(int kind,float h,float front,Color32 lamp,Color32 spill)
        {
            float depth=front+3.99f,z=front-depth*.5f;
            Body(0,h*.5f,z,7.61f,h,depth);
            Hull(.157f,z,7.98f,.314f,depth+.34f,.49f,Ink);
            Hull(h*.5f,z,7.68f,h-.35f,depth,.46f,Casing);
            Hull(h-.235f,z,7.89f,.24f,depth+.25f,.53f,Ink);
            Hull(h-.055f,z,8.05f,.112f,depth+.36f,.59f,Frame);
            Top(0,h+.016f,z,7.16f,depth-.53f,Casing);
            Rooftop(h+.02f,z-.12f,lamp,kind);
            RoofAccess(kind,h,front,lamp);
            // Street-facing glass and a continuous sill. Ventilation grilles
            // and service pipes dress the sides that the player runs past.
            Panel(0,h*.5f,front+.01f,6.64f,h-1,Glass);
            Block(0,.52f,front+.065f,6.63f,.187f,.19f,Frame);
            for(int s=-1;s<=1;s+=2)
            {
                Block(s*3.25f,h*.5f,front+.086f,.26f,h-.3f,.23f,Ink);
                Panel(s*3.25f,h*.57f,front+.206f,.079f,h*.54f,lamp);
                Block(s*3.82f,h*.47f,z,.22f,h*.58f,depth-1.6f,Ink);
                for(int k=0;k<6;k++)
                {
                    float lift=h*(.26f+k*.078f);
                    Facet(P(s*3.94f,lift,z),P(0,0,-s*(depth-2)*.5f),P(0,.059f,0),Frame);
                }
                Block(s*3.91f,h-.39f,z,.19f,.072f,depth-1.26f,lamp);
                float drain=z-(depth*.5f-.94f);
                Pipe(P(4.086f*s,.07f,drain),P(4.086f*s,h+.17f,drain),.15f,Hose);
                Pipe(P(4.086f*s,h+.16f,drain),P(1.69f*s,h+.16f,drain),.151f,Hose);
                for(int j=0;j<3;j++)
                    Block(s*4.05f,(.13f+.34f*j)*h,drain,.424f,.132f,.39f,Lip);
                Block(s*2.7f,h*.5f,-4.04f,.41f,h,.25f,Ink);
                for(int j=0;j<4;j++)Block(s*1.52f,.76f+j*.296f,-4.014f,1.58f,.097f,.063f,Frame);
                Spill(s*3.73f,z,1.41f,depth*.62f,Shade);
            }
            Spill(0,z-1f,5.19f,depth*.62f,Shade);
            Spill(0,front+.39f,4.69f,1.73f,Shade);
            Spill(0,front+1.45f,5.5f,3.54f,spill);
        }

        void Arcade()
        {
            Shell(0,3.6f,2.13f,Pink,new Color32(77,2,34,0));
            Block(0,3.318f,2.49f,7.43f,.39f,.79f,Ink);
            Billboards(3.66f,2.94f);
            for(int s=-1;s<=1;s+=2)
            {
                Panel(s*1.982f,1.642f,2.15f,1.84f,1.74f,new Color32(124,29,100,80));
                for(int j=0;j<5;j++)Panel(s*1.982f,1.025f+j*.285f,2.163f,1.8f,.061f,Ink);
                Block(s*.913f,1.331f,2.224f,.155f,2.66f,.195f,Frame);
                Panel(s*.18f,1.35f,2.163f,.055f,.93f,Pink);
                Pipe(P(s*2.59f,3.22f,2.71f),P(s*2.22f,2.38f,2.55f),.036f,Hose);
                Pipe(P(s*2.22f,2.38f,2.55f),P(s*1.55f,2.6f,2.15f),.036f,Hose);
            }
            Block(0,.071f,2.726f,2.44f,.14f,1.21f,Frame);
            Top(0,.15f,3.238f,2.21f,.063f,Pink);
            for(int j=0;j<7;j++)Top(0,.149f,2.398f+j*.11f,2.05f,.046f,Ink);
            for(int i=-1;i<=1;i++)
            {
                float x=1.711f*i;
                Block(x,3.669f,2.031f,.117f,.116f,1.209f,Hose);
                Top(x,3.741f,1.61f,.211f,.252f,Pewter);
                Top(x,3.747f,1.61f,.089f,.089f,Ink);
            }
            // Separate feeds loop from the fan trunk to the marquee relay.
            Block(.057f,3.746f,.691f,.83f,.237f,.522f,Ink);
            Top(.057f,3.872f,.691f,.628f,.293f,Casing);
            Top(.124f,3.881f,.68f,.311f,.067f,Pink);
            for(int i=-1;i<=1;i+=2)
            {
                var previous=P(.081f*i,3.728f,.715f);
                for(int j=1;j<=6;j++)
                {
                    float t=j/6f;
                    var next=P(i*(.08f+1.655f*t),3.715f+.107f*Sin(t*PI),.719f+.994f*t-.338f*Sin(2*PI*t));
                    Pipe(previous,next,.042f,i<0?Copper:Hose,5);
                    previous=next;
                }
            }
            // Door reader and an intercom on the other side of the glass.
            Block(1.074f,1.409f,2.321f,.329f,.478f,.189f,Ink);
            Panel(1.074f,1.458f,2.421f,.254f,.205f,Port);
            Panel(1.074f,1.459f,2.43f,.154f,.039f,Ice);
            for(int j=0;j<3;j++)Panel(1.003f+.073f*j,1.281f,2.42f,.042f,.048f,j==2?Mint:Lip);
            Block(-.929f,1.644f,2.363f,.172f,.313f,.085f,Ink);
            for(int j=0;j<4;j++)Panel(-.929f,1.709f-.038f*j,2.411f,.112f,.018f,Lip);
            Terminal(-2.31f,2.626f,new Color32(33,106,210,140));
        }

        void Noodles()
        {
            Shell(1,3.42f,1.26f,Gold,new Color32(85,26,2,0));
            Block(0,2.895f,2.11f,7.24f,.27f,2.01f,Rust);
            Block(0,2.86f,3.089f,7.46f,.17f,.207f,Ink);
            for(int i=-1;i<=1;i++)
            {
                float x=i*2.12f,y=2.23f-.18f*Abs(i);
                Post(x,y+.51f,3.22f,.054f,.22f+.18f*Abs(i),Hose,6);
                Post(x,y-.53f,3.22f,.48f,1.06f,new Color32(255,87,27,140),12,false);
                Post(x,y-.365f,3.22f,.60f,.73f,Gold,12);
                Pipe(P(x,y-.36f,3.22f),P(x,y-.376f,3.22f),.597f,Gold,12,true);
                Pipe(P(x,y-.522f,3.22f),P(x,y-.544f,3.22f),.479f,Copper,12,true);
                for(int s=-1;s<=1;s+=2)
                {
                    Post(x,y+s*.533f-.054f,3.22f,.362f,.107f,Copper,10);
                    Post(x,y+s*.289f-.023f,3.22f,.613f,.046f,Rust,12,false);
                }
                Panel(x,y,3.829f,.43f,.112f,Rust);
                Panel(x+.086f*i,y,3.834f,.1f,.39f,Rust);
                Spill(x,3.24f,1.76f,2.85f,new Color32(43,13,1,0));
            }
            Counter(2.1f,Gold);
            // Stacked bowls and two stray chopsticks on the serving hatch.
            for(int j=0;j<3;j++)
            {
                float x=1.42f-1.26f*j;
                Post(x,1.147f,2.22f,.17f,.128f,Cream,8);
                Post(x,1.272f,2.22f,.222f,.05f,Cream,8);
                Post(x,1.32f,2.22f,.179f,.012f,Copper,8);
                for(int s=-1;s<=1;s+=2)
                    Pipe(P(x+s*.04f,1.33f,2.213f),P(x+s*.08f+.16f,1.63f,2.17f),.013f,Cream,4);
            }
        }

        void Counter(float z,Color32 lamp)
        {
            Body(0,.57f,z,5.58f,1.14f,1.21f);
            Block(0,.517f,z,5.42f,1.03f,1.02f,Rust);
            Block(0,1.07f,z,5.78f,.15f,1.22f,Cream);
            Block(0,.201f,z+.533f,5.49f,.12f,.079f,Ink);
            for(int i=-9;i<=9;i++)Panel(i*.273f,.63f,z+.517f,.073f,.67f,Ink);
            Panel(0,.937f,z+.523f,5.27f,.049f,lamp);
        }
        void Cafe()
        {
            Shell(2,2.81f,.46f,Red,new Color32(55,4,13,0));
            Counter(1.04f,Red);
            Block(-1.83f,1.278f,1.08f,.814f,.264f,.59f,Ink);
            Top(-1.83f,1.417f,1.074f,.673f,.374f,Port);
            Panel(-1.821f,1.276f,1.381f,.47f,.064f,Cyan);
            Block(1.017f,1.166f,1.069f,1.57f,.039f,.797f,Hose);
            for(int j=0;j<3;j++)
            {
                float a=.596f+j*.421f;
                Post(a,1.186f,1.07f,.164f,.241f,Cream,8);
                Post(a,1.427f,1.07f,.141f,.008f,Copper,8);
            }
            Block(0,2.65f,.91f,6.42f,.302f,1.11f,Rust);
            var o=P(0,2.75f,1.657f);
            Sign(o,4.38f,.984f,new Color32(66,39,58,165));
            o+=Out*.015f;
            Stroke(o,1.65f,.342f,.818f,-.342f,.122f,Cream);
            Stroke(o,1.65f,-.342f,.818f,.342f,.122f,Cream);
            Stroke(o,.235f,.35f,.501f,-.1f,.122f,Cream);
            Stroke(o,.526f,-.078f,-.339f,-.078f,.122f,Cream);
            Stroke(o,-.183f,.35f,-.183f,-.35f,.123f,Cream);
            Stroke(o,-.74f,.312f,-1.69f,.312f,.12f,Cream);
            Stroke(o,-1.62f,.35f,-.978f,-.35f,.14f,Cream);
            for(int i=-1;i<=1;i++)
            {
                float x=i*2.55f,z=3.63f+.49f*(1-Abs(i));
                Post(x,.04f,z,.37f,.093f,Hose);
                Post(x,.132f,z,.098f,.72f,Pewter,7,false);
                Post(x,.85f,z,.632f,.086f,Rust,12);
                Post(x,.933f,z,.584f,.024f,Cream,12);
                Spill(x,z,1.24f,1.22f,Shade);
                Body(x,.48f,z,1.06f,.96f,1.06f);
                for(int s=-1;s<=1;s+=2)
                {
                    float a=x+.874f*s,b=z+.313f*s;
                    Block(a,.249f,b,.315f,.492f,.315f,Ink);
                    Block(a,.539f,b,.445f,.09f,.436f,Rust);
                    Top(a,.591f,b,.32f,.298f,new Color32(217,85,81,255));
                }
            }
        }

        void Hologram()
        {
            // Animated cylindrical billboard. Separate opaque collars and
            // floating segmented rings keep its silhouette readable from above.
            Body(0,2.38f,0,3.54f,4.76f,3.54f);
            Post(0,.01f,0,2.14f,.22f,Ink,24);
            Post(0,.223f,0,2.038f,.099f,Lip,24);
            Post(0,.32f,0,1.947f,.049f,Mint,24);
            Post(0,.369f,0,1.812f,.26f,Casing,24);
            Post(0,.625f,0,1.542f,2.67f,new Color32(16,164,203,140),24,false);
            Post(0,3.26f,0,1.636f,.157f,Hose,24);
            Post(0,3.41f,0,1.667f,.726f,new Color32(214,108,27,140),24,false);
            Post(0,4.126f,0,1.701f,.116f,Gold,24);
            Post(0,4.24f,0,1.549f,.298f,Casing,24);
            Post(0,4.536f,0,1.34f,.089f,Pewter,24);
            Post(0,4.62f,0,1.221f,.038f,Glass,24);
            Post(0,4.65f,0,.485f,.117f,Ink,12);
            Post(0,4.765f,0,.327f,.076f,Cyan,12);
            for(int i=0;i<24;i++)
            {
                float a=i*PI/12;
                var d=P(Cos(a),0,Sin(a));
                var t=Vector3.Cross(d,Vector3.up);
                Facet(d*1.711f+P(0,3.772f,0),-t*.17f,P(0,.054f,0),Cream);
                Facet(d*1.712f+P(0,3.774f,0)-t*.1f,t*(-.027f),P(0,.19f,0),Cream);
                Facet(d*1.127f+P(0,4.677f,0),t*.122f,d*.069f,i%4==0?Gold:Cyan);
                if(i%3==0)
                {
                    Facet(d*1.552f+P(0,1.934f,0),-t*.033f,P(0,1.196f,0),Cyan);
                    Pipe(d*1.579f+P(0,.72f,0),d*1.579f+P(0,1.17f+.3f*(i%4),0),.056f,Ice,6);
                    Pipe(d*1.739f+P(0,.13f,0),d*1.739f+P(0,.76f,0),.098f,Pewter,7,true);
                    Pipe(d*.411f+P(0,4.715f,0),d*.971f+P(0,4.715f,0),.063f,Frame,6);
                }
            }
            Spill(0,0,2.86f,2.86f,Shade);
            Spill(0,0,5.25f,5.25f,new Color32(1,63,97,0));
            for(int s=-1;s<=1;s+=2)
            {
                float x=3.63f*s;
                Post(x,.014f,-1,.49f,.331f,Ink);
                Post(x,.34f,-1,.28f,.72f,Frame);
                Post(x,1.052f,-1,.351f,.074f,Gold);
                Body(x,.536f,-1,.71f,1.07f,.71f);
                Spill(x,-1,1.51f,1.51f,new Color32(74,29,1,0));
            }
        }

        void Exchange()
        {
            Shell(4,3.21f,1.83f,Cyan,new Color32(1,23,87,0));
            for(int i=-1;i<=1;i++)Terminal(i*2.08f,2.38f,new Color32(22,108,219,140));
            var o=P(.53f,3.43f,2.541f);
            Sign(o,4.67f,1.43f,new Color32(24,128,222,140));
            o+=Out*.017f;
            for(int i=0;i<5;i++)
            {
                float y=.419f-i*.196f;
                Stroke(o,-1.92f,y,.62f-.127f*(i%3),y,i==0?.113f:.05f,i==0?Ice:Port);
            }
            for(int i=0;i<3;i++)
            {
                float x=1.27f+i*.255f;
                Stroke(o,x+.15f,.4f,x-.11f,0,.106f,Ice);
                Stroke(o,x-.11f,0,x+.15f,-.41f,.109f,Ice);
            }
            Block(-2.39f,2.923f,2.018f,1.211f,.491f,.441f,Ink);
            Panel(-2.39f,2.92f,2.241f,.84f,.13f,Cyan);
        }

        void Nursery()
        {
            Shell(5,3.84f,1.81f,Mint,new Color32(2,70,31,0));
            for(int i=-1;i<=1;i++)
            {
                float x=i*2.076f;
                Post(x,0,2.61f,.841f,.61f,Frame,12);
                Post(x,.61f,2.61f,.797f,.085f,Mint,12);
                Post(x,.69f,2.61f,.733f,2.086f,new Color32(18,112,86,80),12,false);
                Post(x,2.771f,2.61f,.798f,.246f,Hose,12);
                Post(x,3.013f,2.61f,.618f,.026f,Mint);
                Body(x,1.503f,2.61f,1.29f,3.006f,1.36f);
                for(int s=-1;s<=1;s+=2)
                {
                    float a=x+.614f*s;
                    Pipe(P(a,.674f,3.089f),P(a,2.793f,3.089f),.048f,Pewter,6);
                    for(int j=0;j<4;j++)
                        Panel(x+.173f*s,.91f+j*.124f,3.375f,.234f,.06f,j+i<2?Mint:Ink);
                }
                Panel(x,1.98f,3.38f,.756f,.195f,Ice);
                Panel(x,1.98f,3.386f,.192f,.756f,Ice);
                Pipe(P(x,3.07f,2.61f),P(x,3.451f,2.61f),.143f,Hose);
                Pipe(P(x,3.451f,2.67f),P(x,3.451f,1.79f),.143f,Hose);
            }
        }
        void Garage()
        {
            Shell(6,4.36f,2.74f,Red,new Color32(68,2,7,0));
            Panel(0,1.73f,2.789f,5.684f,3.4f,Ink);
            for(int j=0;j<14;j++)
            {
                float y=.238f+j*.21f;
                Block(0,y,2.837f,5.39f,.178f,.154f,j==3||j==4?Rust:Frame);
                Panel(0,y+.056f,2.92f,5.34f,.034f,Lip);
            }
            for(int s=-1;s<=1;s+=2)
            {
                Block(s*2.897f,1.642f,2.899f,.38f,3.284f,.452f,Rust);
                for(int j=0;j<6;j++)
                    Facet(P(s*2.897f,.325f+j*.261f,3.133f),P(.171f,.095f*s,0),P(0,.054f,0),Gold);
                Pipe(P(s*3.32f,.073f,3.742f),P(s*3.32f,.96f,3.742f),.193f,Ink,8,true);
                Post(s*3.32f,.699f,3.742f,.207f,.105f,Red,8,false);
            }
            Block(0,3.541f,3.12f,6.81f,.443f,1.039f,Ink);
            Panel(0,3.571f,3.649f,6.24f,.084f,Red);
            var o=P(0,4.1f,3.509f);
            Sign(o,4.73f,1.04f,new Color32(157,19,45,140));
            o+=Out*.013f;
            for(int i=-3;i<=3;i++)
            {
                float x=i*.594f;
                Stroke(o,x+.166f,.317f,x,-.036f,.137f,Gold);
                Stroke(o,x-.174f,.316f,x,-.036f,.137f,Gold);
            }
            Stroke(o,-2.14f,-.291f,2.14f,-.291f,.074f,Cream);
        }
        void Vinyl()
        {
            Shell(7,3.24f,1.98f,Violet,new Color32(43,9,88,0));
            var disk=P(0,2.69f,2.91f);
            Pipe(disk-Out*.57f,disk,1.618f,Hose,24,true);
            Pipe(disk,disk+Out*.05f,1.561f,Pink,24,true);
            Pipe(disk+Out*.05f,disk+Out*.09f,1.458f,Glass,24,true);
            Pipe(disk+Out*.09f,disk+Out*.126f,.528f,Violet,16,true);
            Pipe(disk+Out*.126f,disk+Out*.149f,.209f,Ink,12,true);
            for(int i=0;i<32;i++)
            {
                float a=i*PI/16;
                var d=P(Cos(a),0,0)+Rise*Sin(a);
                float r=.09f+.274f*Abs(Sin(2.6f*i+seed));
                Facet(disk+Out*.102f+d*(.69f+r),d*r,Vector3.Cross(Out,d)*.049f,i%5==1?Cyan:Violet);
            }
            for(int s=-1;s<=1;s+=2)
            {
                float x=2.49f*s;
                Body(x,1.321f,2.56f,1.115f,2.642f,1.01f);
                Block(x,1.321f,2.56f,1.115f,2.642f,1.01f,Ink);
                for(int j=0;j<=1;j++)
                {
                    var c=P(x,.775f+j*1.146f,3.031f);
                    Pipe(c,c+P(0,0,.104f),.48f,Frame,12,true);
                    Pipe(c+P(0,0,.104f),c+P(0,0,.143f),.407f,Hose,12,true);
                    Pipe(c+P(0,0,.143f),c+P(0,0,.179f),.177f,j==0?Violet:Pink,12,true);
                }
            }
        }
        public void Build(int kind)
        {
            switch(kind)
            {
                case 0: Arcade();break;
                case 1: Noodles();break;
                case 2: Cafe();break;
                case 3: Hologram();break;
                case 4: Exchange();break;
                case 5: Nursery();break;
                case 6: Garage();break;
                case 7: Vinyl();break;
                default: throw new System.ArgumentOutOfRangeException(nameof(kind));
            }
        }
    }
}
}
