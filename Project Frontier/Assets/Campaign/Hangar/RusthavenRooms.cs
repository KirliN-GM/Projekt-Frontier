namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class ColonyWorks
{
    // One open-top room. All measurements are in metres in its local frame.
    // Keep the centre line free from the front threshold to the service exit.
    // The district builder batches this into its current mesh.
    void RustRoom(Vector3 center,float width,float depth,float yaw,int style,int seed)
    {
        new RustCabin(this,center,width,depth,yaw,style,seed).Build();
    }

    sealed class RustCabin
    {
        readonly ColonyWorks site;
        readonly Vector3 anchor;
        readonly Quaternion basis;
        readonly float yaw, x, z, height;
        readonly int kind, serial;
        readonly Color32 paint, beacon;
        const float Slab=.26f, Door=2.84f;
        static readonly Color32
            Tar=new(37,34,36,255), Iron=new(72,73,75,255), Rust=new(163,85,54,255),
            Oxide=new(109,62,47,255), Brass=new(201,150,78,255), Board=new(144,105,73,255),
            Grey=new(142,140,132,255), Linen=new(208,192,159,255), Wine=new(121,57,51,255),
            Moss=new(104,117,95,255), Petrol=new(62,107,114,255), Signal=new(95,219,207,36),
            Amber=new(249,152,55,34), Lamp=new(246,219,147,49);

        public RustCabin(ColonyWorks site,Vector3 center,float width,float depth,float yaw,int style,int seed)
        {
            this.site=site;
            anchor=center;
            basis=Quaternion.Euler(0,yaw,0);
            this.yaw=yaw;
            kind=style;
            serial=seed&255;
            x=width*.5f;
            z=depth*.5f;
            height=2.46f+.064f*(serial%5);
            beacon=style==4 || style==7 ? Signal : Amber;
            paint=style switch {
                1=>Rust,2=>Board,3=>Wine,4=>new Color32(172,187,172,255),
                5=>Oxide,6=>Brass,7=>Petrol,_=>serial%2==0?Moss:Grey
            };
        }

        static Vector3 V(float a,float b,float c)=>new(a,b,c);
        Vector3 World(Vector3 v)=>anchor+basis*v;
        void Block(Vector3 p,Vector3 a,Vector3 b,Vector3 c,Color32 tint)
        {
            var w=World(p);
            a=basis*a; b=basis*b; c=basis*c;
            site.Quad(w+c,a,b,tint);site.Quad(w-c,-a,b,tint);
            site.Quad(w+a,b,c,tint);site.Quad(w-a,-b,c,tint);
            site.Quad(w+b,c,a,tint);site.Quad(w-b,-c,a,tint);
        }
        void Box(float a,float b,float c,float w,float h,float d,Color32 tint,float angle=0)
        {
            var q=angle==0 ? Quaternion.identity : Quaternion.Euler(0,angle,0);
            Block(V(a,b,c),q*V(w*.5f,0,0),V(0,h*.5f,0),q*V(0,0,d*.5f),tint);
        }
        void Patch(float a,float y,float c,float w,float d,Color32 tint,float angle=0)
        {
            var q=angle==0 ? basis : basis*Quaternion.Euler(0,angle,0);
            site.Quad(World(V(a,y,c)),q*V(0,0,d*.5f),q*V(w*.5f,0,0),tint);
        }
        void Beam(Vector3 start,Vector3 end,float gauge,Color32 tint)
        {
            var line=end-start;
            var u=Vector3.Cross(Abs(line.normalized.y)>.94f?Vector3.right:Vector3.up,line).normalized;
            var v=Vector3.Cross(line.normalized,u);
            Block((start+end)*.5f,u*(gauge*.5f),v*(gauge*.5f),line*.5f,tint);
        }

        // Axial caps are triangle fans. The same geometry serves as tanks,
        // table tops, pipes and wheels with independent sidewall colours.
        void Drum(float a,float b,float c,float r,float length,Color32 shell,Color32 cap,
                  bool wheel=false,int count=10)
        {
            Vector3 center=World(V(a,b,c));
            var normal=basis*(wheel?Vector3.right:Vector3.up);
            var axis=normal*(length*.5f);
            var u=basis*(wheel?Vector3.forward:Vector3.right)*r;
            var v=basis*(wheel?Vector3.up:Vector3.forward)*r;
            void Vertex(Vector3 p,Vector3 n)
            {
                site.pos.Add(p);site.normals.Add(n);site.colors.Add(cap);
            }
            int first=site.pos.Count;
            Vertex(center+axis,normal);Vertex(center-axis,-normal);
            Vector3 edge=u;
            for(int i=0;i<count;i++)
            {
                float t=2*PI*(i+1)/count;
                Vector3 next=i==count-1?u:u*Cos(t)+v*Sin(t);
                int start=site.pos.Count;
                Vertex(center+axis+edge,normal);Vertex(center-axis+edge,-normal);
                Vertex(center+axis+next,normal);Vertex(center-axis+next,-normal);
                site.indices.Add(first);site.indices.Add(start+2);site.indices.Add(start);
                site.indices.Add(first+1);site.indices.Add(start+1);site.indices.Add(start+3);
                site.Quad(center+(edge+next)*.5f,axis,(next-edge)*.5f,shell);
                edge=next;
            }
        }

        void Obstacle(float a,float c,float w,float h,float d,string id)
        {
            // The navigation grid samples world y=1, including on raised pads.
            float baseY=Max(0,anchor.y);
            site.Solid(World(V(a,(h-baseY)*.5f,c)),V(w,h+baseY,d),id,yaw);
        }

        public void Build()
        {
            Ground();
            for(int sign=-1;sign<=1;sign+=2)
            {
                Wall(sign*(x-Slab*.5f),0,2*z,true,sign);
                Entrance(sign);
            }
            Utilities();
            float left=-x+Slab+.66f,right=-left,back=z-1.6f;
            switch(kind)
            {
                case 0:
                    Rug();
                    Bed(left,back,false);Bed(right,back,false);
                    Locker(-1,-z+1.23f);
                    if(z>3.7f) Crate(right,-z+1.28f,0);
                    break;
                case 1:
                    Workbench(1,back-.08f);Tank(left,back+.55f);
                    Tank(left,back-.65f);
                    Tyres(left,-z+1.27f);
                    Locker(1,-z+1.3f);
                    break;
                case 2:
                    for(int i=-1;i<=1;i+=2)
                    {
                        float a=i*right;
                        Crate(a,z-1.08f,2);
                        Crate(a,z-2.37f,serial%2);
                        Crate(a,-z+1.12f,i>0?0:1);
                        if(z>4.1f) Crate(a,-z+2.42f,1);
                    }
                    break;
                case 3:
                    Rug();
                    Table(1,back-.18f);
                    Table(-1,-back+.09f);
                    if(z>4.15f) Table(-1,back-.1f);
                    Locker(1,-z+1.06f);
                    break;
                case 4:
                    Bed(left,back,true);Bed(right,-back,true);
                    Locker(-1,-z+1.18f);
                    Workbench(1,back);
                    break;
                case 5:
                    Ruin(left,back);
                    break;
                case 6:
                    Bike(left,0);
                    Workbench(1,back);Tyres(right,-back);
                    if(z>4.1f) Crate(left,z-1.26f,0);
                    break;
                default:
                    Wash(1);Wash(-1);
                    break;
            }
            Weathering();
            if(kind==1 || kind==5 || kind==6) FoundryRoof();
        }

        // Remnants of a half roof over the workshop benches. The open
        // centre exposes the entire passage to the top-down camera.
        void FoundryRoof()
        {
            int side=serial%2==0?1:-1;
            float rim=side*(x-.15f),mid=rim-side*.84f;
            float high=height+.12f;
            for(int i=-1;i<=1;i++)
            {
                float c=i*(z-.5f);
                Box(mid,high,c,2.1f,.15f,.14f,Iron);
                Beam(V(rim,high-.82f,c),V(mid-side*.58f,high,c),.094f,Oxide);
            }
            Box(mid-side*.76f,high,0,.112f,.135f,2*z,Tar);
            int slats=CeilToInt(z*3.8f);
            float pitch=(2*z-.35f)/slats;
            for(int i=0;i<slats;i++)
            {
                float damage=Sin(serial+i*17.84f);
                if(damage>(kind==5?.12f:.91f))continue;
                float c=-z+.17f+(i+.5f)*pitch;
                float length=1.84f-.59f*damage;
                float a=rim+side*(.14f-length*.5f);
                var sheet=Color32.Lerp(kind==1?Petrol:Board,Oxide,.51f+.49f*damage);
                Box(a,high+.11f,c,length,.079f,pitch-.025f,sheet);
                Box(a,high+.16f,c-.17f,length,.063f,.056f,damage<-.35f?Grey:Rust);
            }
            // Stacks, collars and rain caps break the low skyline.
            float stack=-rim,c0=z*.46f;
            Box(stack,height,c0,.66f,.42f,1.26f,Iron);
            for(int j=0;j<(kind==6?2:1);j++)
            {
                float c=c0-.29f+j*.61f,h=1.47f+.25f*(serial%3)-j*.36f;
                Drum(stack,height+h*.5f,c,.204f,h,Oxide,Tar,false,8);
                Drum(stack,height+.44f,c,.235f,.16f,Grey,Iron,false,8);
                Drum(stack,height+h-.19f,c,.226f,.26f,Tar,Tar,false,8);
                Drum(stack,height+h,c,.31f,.129f,Iron,Rust,false,8);
                Drum(stack,height+h+.069f,c,.224f,.024f,Oxide,Tar,false,8);
            }
            Box(-rim,high+.042f,-1.08f,.57f,.24f,1.74f,Tar);
            Box(-rim,high+.15f,-1.08f,.42f,.061f,1.48f,kind==5?Oxide:Lamp);
        }

        void Ground()
        {
            Color32 deck=kind==7?new Color32(109,125,133,255):new Color32(104,88,84,255);
            int cols=CeilToInt(x),rows=CeilToInt(z);
            float w=2*x/cols,d=2*z/rows;
            Patch(0,.026f,0,2*x,2*z,Tar);
            for(int i=0;i<cols;i++)for(int j=0;j<rows;j++)
            {
                Color32 tile=Color32.Lerp(deck,Iron,((i*3+j*5+serial)%7)*.047f);
                // Bake the shadow under the outer walls and the two service
                // lamps into the deck. No runtime lights or shadow casters.
                int grid=cols*rows>=20?2:3;
                float sw=(w-.025f)/grid,sd=(d-.025f)/grid;
                for(int u=0;u<grid;u++)for(int v=0;v<grid;v++)
                {
                    float a=-x+i*w+.0125f+sw*u,c=-z+j*d+.0125f+sd*v;
                    int first=site.colors.Count;
                    Patch(a+sw*.5f,.032f,c+sd*.5f,sw,sd,tile);
                    for(int k=0;k<4;k++)
                    {
                        float dx=x-Abs(a+(k>=2?sw:0)),pz=c+(k==1||k==2?sd:0);
                        float dist=Min(dx,z-Abs(pz));
                        var col=Color32.Lerp(tile,Tar,.89f-.71f*dist);
                        float light=1f-Abs(dx-1.11f)*.71f-Abs(z-pz-1.19f)*.62f;
                        site.colors[first+k]=Color32.Lerp(col,Linen,light*.63f);
                    }
                }
            }
            // Painted shadowing under the wall footings keeps the silhouette
            // legible even with mobile shadow casting disabled.
            for(int side=-1;side<=1;side+=2)
            {
                Patch(side*(x-.3f),.035f,0,.54f,2*z-.42f,Iron);
                Patch(side*(x-.29f),.037f,0,.25f,2*z-.4f,Tar);
            }
            for(int i=0;i<15;i++)
            {
                float px=Sin(i*13.9f+serial)*(x-.6f), pz=Cos(i*7.78f-serial)*(z-.48f);
                Patch(px,.04f+i*.0002f,pz,.085f+i%4*.056f,.046f+i%3*.02f,
                    i%4==0?Grey:i%3==0?Oxide:Iron,i*53);
            }
        }

        void Weathering()
        {
            // Fractured plate joints, oil stains and scraps of loose paperwork.
            // Keep the doorway and central path entirely walkable.
            bool dense=kind!=2;
            for(int i=0;i<(dense?9:5);i++)
            {
                float t=serial*1.72f+i*4.86f;
                float a=Sin(t)*(x-1.06f),c=Cos(3.21f*t)*(z-.85f);
                for(int j=0;j<4;j++)
                {
                    float w=.52f-j*.071f;
                    Patch(a,.054f+j*.001f,c,w,.045f+j*.038f,j==3?Iron:Tar,t*42+j*51);
                    a+=Cos(t*.6f+j)*.213f;
                    c+=Sin(t+j)*.174f;
                }
                if(i%2==0)
                {
                    Patch(a,.062f,c,.284f,.381f,Grey,31*i);
                    Patch(a+.12f,.064f,c-.075f,.22f,.284f,Linen,23*i);
                    Patch(a+.12f,.066f,c-.075f,.164f,.042f,Oxide,23*i);
                }
            }

            for(int side=-1;side<=1;side+=2)
            {
                // Inset shadows follow each row of lockers and cabinets.
                for(int j=-1;j<=1;j+=2)
                {
                    float px=side*(x-.993f),pz=j*(z-1.56f);
                    Patch(px,.05f,pz,1.52f,2.25f,new Color32(56,48,48,255));
                    Patch(px,.051f,pz,1.32f,2.01f,Tar);
                }
                float rim=side*(x-.56f);
                int max=dense?9:5;
                for(int j=0;j<max;j++)
                {
                    float t=j*24.4f+serial;
                    float a=side*Max(1.11f,x-1.99f+.35f*Sin(t));
                    float c=(z-.93f)*Cos(t*2.7f);
                    float size=.083f+(j%4)*.06f;
                    Patch(a,.056f,c,size+.1f,size*.86f,Tar,t);
                    Box(a,.094f,c,size,.085f,size*.69f,j%3==0?Grey:(j%3==1?Oxide:Board),t);
                }
                if(!dense||kind==7)continue;
                // High wall shelves hang above the work surface. Alternate
                // enamel tins, spare cells and tool cases between rooms.
                Box(rim,2.01f,0,.604f,.089f,1.86f,Iron);
                for(int j=-1;j<=1;j+=2)
                {
                    Box(rim,2.167f,j*.88f,.59f,.352f,.064f,Oxide);
                    Box(rim-side*.291f,2.04f,j*.604f,.048f,.092f,.437f,beacon);
                }
                for(int j=0;j<5;j++)
                {
                    float c=(j-2)*.311f,h=.204f+.064f*((serial+j)%4);
                    Box(rim,2.047f+h*.5f,c,.362f,h,.269f,j%3==1?Petrol:(j%2==0?Board:paint));
                    Box(rim,2.053f+h,c,.389f,.046f,.277f,j%2==0?Linen:Tar);
                }
                if(x<3.12f || (kind==6 && side<0 && x<3.54f))continue;
                float tray=side*Max(1.56f,x-1.98f);
                float mid=side*(serial%3-1)*.34f;
                // Flat trays of salvaged tools, rods, bent spanners or books.
                Patch(tray,.063f,mid,1.025f,1.467f,Tar);
                Box(tray,.097f,mid,.94f,.065f,1.344f,kind==0?Board:Iron);
                for(int j=-1;j<=1;j+=2)
                    Box(tray+j*.44f,.13f,mid,.064f,.122f,1.323f,Oxide);
                if(kind==0||kind==3||kind==4)
                {
                    Box(tray,.177f,mid-.292f,.493f,.091f,.538f,Linen,-22);
                    Box(tray,.24f,mid-.266f,.447f,.047f,.523f,kind==4?Petrol:Wine,12);
                    Box(tray,.274f,mid-.266f,.29f,.026f,.089f,Brass,12);
                    Drum(tray,.245f,mid+.399f,.149f,.259f,paint,Tar,false,8);
                    Drum(tray,.37f,mid+.399f,.166f,.061f,Grey,beacon,false,8);
                }
                else
                {
                    for(int j=-1;j<=1;j+=2)
                    {
                        float a=tray+j*.225f,c=mid+j*.343f;
                        Box(a,.175f,mid,.071f,.082f,.783f,j<0?Rust:Grey,11);
                        Box(a+j*.06f,.179f,c,.256f,.103f,.137f,j<0?Iron:Brass,11);
                    }
                    Drum(tray,.209f,mid,.129f,.16f,Tar,Grey,false,8);
                }
            }
        }

        void Wall(float a,float c,float len,bool side,int sign)
        {
            void Part(float at,float y,float outwards,float w,float h,float d,Color32 tint)
            {
                if(side)Box(a+outwards*sign,y,c+at,d,h,w,tint);
                else Box(a+at,y,c+outwards*sign,w,h,d,tint);
            }
            Obstacle(a,c,side?Slab:len,height+.065f,side?len:Slab,"Rusthaven | wall");
            Part(0,height*.5f,0,len,height,Slab-.04f,Iron);
            Part(0,.19f,0,len,.32f,Slab,Oxide);
            Part(0,height-.15f,0,len,.24f,Slab,Tar);
            Part(0,1.96f,-.132f,len,.093f,.043f,paint);
            int n=CeilToInt(len/1.53f);
            float span=len/n;
            for(int i=0;i<n;i++)
            {
                int variant=(serial+i*11+(sign+1)*2)%7;
                float px=-len*.5f+(i+.5f)*span;
                var panel=Color32.Lerp(Grey,paint,.23f+variant*.084f);
                int first=site.pos.Count;
                Part(px,height*.5f,0,span-.057f,height-.72f,Slab-.014f,panel);
                // Vary the patina per plate and darken the foot of the wall.
                // All values are baked into the existing vertex colours.
                float age=kind==5?.64f:.15f+.045f*variant;
                for(int v=first;v<site.pos.Count;v++)
                {
                    float baseWear=Clamp01(1.05f-site.pos[v].y/height);
                    var stain=Color32.Lerp(Rust,Tar,baseWear*.76f);
                    site.colors[v]=Color32.Lerp(panel,stain,baseWear*.36f+age*.63f);
                }
                if(variant%3!=0 && variant!=4)
                {
                    // Runoff from the fasteners beneath the external band.
                    var along=basis*(side?Vector3.forward:Vector3.right);
                    var outDir=basis*(side?Vector3.right:Vector3.forward)*sign;
                    var edge=World(V(a,1.705f,c))+along*px+outDir*.126f;
                    for(int j=0;j<3;j++)
                    {
                        float run=.14f+.53f*Abs(Sin(serial+i*7+j*3.5f));
                        var strip=along*(.031f+.013f*j)*(side?-sign:sign);
                        var down=Vector3.up*(run*.5f);
                        site.Quad(edge+along*(j*.11f-.31f)-down,strip,down,
                            Color32.Lerp(panel,Oxide,.64f-j*.12f));
                    }
                }
                Part(px,height+.015f,0,span-.029f,.092f,Slab+.018f,variant==0?Rust:Grey);
                Part(px,1.77f,.126f,span-.06f,.136f,.036f,paint);
                Part(px+span*.49f,height*.5f,0,.069f,height+.075f,Slab+.047f,variant==3?Rust:Iron);
                if(variant%3==0)
                {
                    Part(px,1.25f,.131f,.63f,.52f,.05f,Tar);
                    for(int j=0;j<3;j++)
                        Part(px,1.1f+j*.14f,.158f,.55f,.051f,.067f,Iron);
                }
                else if(variant==4)
                {
                    Part(px,1.28f,-.138f,.45f,.48f,.068f,Board);
                    Part(px,1.28f,-.178f,.32f,.35f,.036f,Linen);
                    Part(px,1.28f,-.201f,.22f,.073f,.032f,Wine);
                }
            }
        }

        void Entrance(int sign)
        {
            float span=x-Slab-Door*.5f;
            float line=sign*(z-Slab*.5f);
            for(int i=-1;i<=1;i+=2)
            {
                float a=i*(Door+span)*.5f;
                Wall(a,line,span,false,sign);
                float post=i*(Door*.5f+.074f);
                Box(post,height*.5f,line,.19f,height+.12f,.29f,paint);
                Box(post,1.68f,line,.205f,.31f,.307f,Tar);
                Box(post,1.68f,line,.211f,.114f,.311f,beacon);
                Box(post,height+.085f,line,.18f,.05f,.24f,beacon);
                Box(post,.31f,line,.237f,.49f,.31f,Iron);
                // High-contrast sill marks also read in the overhead view.
                for(int j=0;j<3;j++)
                    Patch(i*(1.16f-j*.216f),.065f,line,.107f,.242f,Brass,-24*i);
            }
            Box(0,.036f,line,Door,.046f,Slab,Tar);
            Box(0,.061f,line,1.05f,.008f,.061f,beacon);
            // Gate identification using the same two-tone strips on every
            // building of the same type, with a red cross for the infirmary.
            float tag=-sign*(Door*.5f+.56f);
            Box(tag,1.39f,line+sign*.16f,.56f,.59f,.085f,kind==4?Linen:Iron);
            if(kind==4)
            {
                Box(tag,1.4f,line+sign*.21f,.36f,.118f,.03f,Wine);
                Box(tag,1.4f,line+sign*.22f,.118f,.36f,.03f,Wine);
            }
            else for(int i=0;i<3;i++)
                Box(tag+(i-1)*.142f,1.39f,line+sign*.21f,.084f,
                    (kind&(1<<i))!=0?.33f:.15f,.027f,i==0?beacon:Linen);
        }

        void Utilities()
        {
            // Paired hanging service cables and a junction cabinet, always
            // tucked against the wall so they do not obscure a shot.
            for(int side=-1;side<=1;side+=2)
            {
                float a=side*(x-.336f);
                for(int wire=0;wire<2;wire++)
                {
                    Vector3 Wire(int i)
                    {
                        float t=i/7f;
                        return V(a-wire*side*.05f,2.25f-(.27f+wire*.09f)*Sin(PI*t),Lerp(-z+.7f,z-.7f,t));
                    }
                    for(int i=0;i<7;i++)Beam(Wire(i),Wire(i+1),.027f,wire==0?Tar:Rust);
                }
                Box(a,2.18f,-z+.71f,.2f,.37f,.28f,Iron);
                Box(a,2.2f,-z+.71f,.22f,.088f,.21f,beacon);
                Box(a,2.22f,z-.8f,.21f,.22f,.87f,Tar);
                Box(a,2.22f,z-.8f,.23f,.135f,.72f,Lamp);
            }
        }


        void Rug()
        {
            float width=Min(4.09f,2*x-2.42f), length=2*z-2.13f;
            Patch(0,.044f,0,width,length,Oxide);
            Patch(0,.045f,0,width-.13f,length-.13f,Board);
            Patch(0,.046f,0,width-.21f,length-.21f,Wine);
            for(int side=-1;side<=1;side+=2)
            {
                Patch(side*(width*.5f-.25f),.047f,0,.108f,length-.41f,Oxide);
                for(int j=-3;j<=3;j++)
                    Patch(side*(width*.5f-.36f),.048f,j*length*.102f,.142f,.14f,Board,45);
            }
            for(int i=-1;i<=1;i++)
            {
                Patch(0,.047f,i*length*.25f,.76f,.76f,Oxide,45);
                Patch(0,.048f,i*length*.25f,.51f,.51f,Board,45);
                Patch(0,.049f,i*length*.25f,.42f,.42f,Wine,45);
            }
        }

        void Bed(float a,float c,bool clinic)
        {
            Obstacle(a,c,1.04f,.69f,2.1f,"Rusthaven | cot");
            Patch(a,.052f,c,1.15f,2.21f,Tar);
            Color32 cover=clinic?Petrol:(serial%3==1?Moss:Board);
            for(int side=-1;side<=1;side+=2)
            {
                Box(a,.35f,c+side*.93f,1,.62f,.082f,Iron);
                Box(a+side*.49f,.5f,c,.09f,.115f,2.1f,Grey);
                if(clinic)
                {
                    Box(a+side*.5f,.84f,c+.25f,.048f,.055f,1.17f,Linen);
                    for(int i=0;i<4;i++)Box(a+side*.5f,.69f,c-.28f+i*.35f,.036f,.27f,.036f,Linen);
                }
            }
            Box(a,.58f,c,.98f,.214f,2.04f,Linen);
            Box(a,.656f,c-.27f,1.009f,.139f,1.43f,cover);
            Box(a,.735f,c+.35f,1.028f,.045f,.19f,clinic?Signal:Brass);
            Box(a,.758f,c+.75f,.79f,.145f,.39f,Linen,3);
            Box(a,.68f,c+1.031f,1.04f,.6f,.078f,clinic?Grey:Oxide);
            if(!clinic)return;
            Box(a,1.32f,c+1.03f,.06f,.83f,.06f,Iron);
            Box(a,1.62f,c+1.02f,.62f,.37f,.09f,Tar);
            for(int i=0;i<5;i++)
                Box(a-.19f+i*.09f,1.61f,c+.966f,.056f,.062f+.043f*(i%3),.03f,Signal);
        }

        void Locker(int side,float c)
        {
            float a=side*(x-.6f),face=a-side*.306f;
            Obstacle(a,c,.63f,1.84f,1.18f,"Rusthaven | locker");
            Box(a,.94f,c,.6f,1.81f,1.16f,Iron);
            for(int j=-1;j<=1;j+=2)
            {
                float door=c+j*.284f;
                Box(face,.94f,door,.046f,1.64f,.52f,paint);
                Box(face-side*.046f,.92f,door-j*.16f,.091f,.17f,.064f,Tar);
                Box(face-side*.03f,1.18f,door,.036f,.123f,.225f,Linen);
                for(int i=0;i<3;i++)
                    Box(face-side*.027f,1.48f+i*.07f,door,.035f,.023f,.28f,Iron);
            }
        }

        void Crate(float a,float c,int layers)
        {
            Obstacle(a,c,1.04f,.64f*(layers+1),1.03f,"Rusthaven | cargo");
            Patch(a,.052f,c,1.17f,1.12f,Tar);
            for(int i=0;i<=layers;i++)
            {
                float y=.35f+.63f*i,w=1.04f-i*.108f,d=1.01f-i*.132f;
                Box(a,y,c,w,.62f,d,(i+serial)%2==1?Board:Brass);
                Box(a,y+.298f,c,.11f,.039f,d+.01f,Linen);
                Box(a,y+.325f,c,.011f,.013f,d,Tar);
                for(int sign=-1;sign<=1;sign+=2)
                    Box(a+sign*w*.34f,y,c,.048f,.635f,d+.015f,Iron);
                float face=a-Sign(a)*w*.5f;
                Box(face,y+.09f,c,.041f,.186f,.34f,Linen);
                for(int j=0;j<4;j++)
                    Box(face-Sign(a)*.024f,y+.09f,c-.093f+.044f*j,.018f,.105f,j==2?.029f:.016f,Iron);
            }
        }

        void Workbench(int side,float c)
        {
            float a=side*(x-.72f),panel=a+side*.333f;
            Obstacle(a,c,.81f,.94f,2.17f,"Rusthaven | workbench");
            for(int i=-1;i<=1;i+=2)
                Box(a,.47f,c+i*.95f,.71f,.89f,.119f,Iron);
            Box(a,.9f,c,.82f,.12f,2.19f,kind==4?Linen:Board);
            Box(a,.47f,c+.55f,.692f,.735f,.82f,Tar);
            for(int i=0;i<3;i++)
            {
                Box(a-side*.345f,.238f+i*.231f,c+.55f,.061f,.19f,.785f,paint);
                Box(a-side*.389f,.268f+i*.231f,c+.55f,.071f,.043f,.3f,Iron);
            }
            Box(panel,1.37f,c,.091f,.91f,2.12f,Iron);
            Box(panel-side*.07f,1.56f,c+.42f,.065f,.07f,.88f,Brass);
            for(int i=0;i<4;i++)
            {
                float tool=c+.088f+i*.216f;
                Box(panel-side*.11f,1.412f,tool,.044f,.352f-i*.023f,.046f,Grey);
                Box(panel-side*.12f,1.55f,tool,.069f,.061f,.145f,i==0?Rust:Linen);
            }
            Box(a,1.092f,c+.48f,.39f,.245f,.64f,kind==4?Linen:Wine);
            Box(a,1.217f,c+.48f,.42f,.059f,.66f,Tar);
            Box(a,1.256f,c+.48f,.056f,.092f,.277f,Brass);
            Box(panel-side*.084f,1.407f,c-.512f,.11f,.564f,.843f,Tar);
            Box(panel-side*.143f,1.406f,c-.512f,.033f,.451f,.756f,Petrol);
            for(int i=0;i<4;i++)
                Box(panel-side*.17f,1.536f-i*.078f,c-.54f,.024f,.025f,.49f-.078f*i,Signal);
            Box(a-side*.154f,1,c-.533f,.208f,.081f,.67f,Iron);
        }

        void Tank(float a,float c)
        {
            Obstacle(a,c,.788f,1.58f,.788f,"Rusthaven | compressor");
            Drum(a,.805f,c,.405f,1.54f,Rust,Oxide);
            for(int i=0;i<3;i++)Drum(a,.16f+i*.646f,c,.434f,.098f,Iron,Grey);
            Drum(a,1.629f,c,.183f,.134f,Iron,Brass);
            Drum(a,1.737f,c,.075f,.166f,Brass,Tar);
            Drum(a,1.812f,c,.188f,.039f,Wine,Rust);
            Drum(a+.415f,1.156f,c,.147f,.129f,Iron,Linen,true);
            Beam(V(a+.49f,1.15f,c),V(a+.49f,1.233f,c-.065f),.027f,Wine);
            Beam(V(a,1.707f,c),V(a-.538f,1.707f,c),.064f,Brass);
            Beam(V(a-.538f,1.715f,c),V(a-.538f,.229f,c),.064f,Oxide);
        }

        void Tyres(float a,float c)
        {
            Obstacle(a,c,.862f,.79f,.862f,"Rusthaven | tyres");
            for(int i=0;i<3;i++)
            {
                Drum(a,.174f+i*.242f,c,.443f,.235f,Tar,Iron);
                Drum(a,.174f+i*.242f,c,.45f,.037f,Iron,Tar);
            }
            Drum(a,.77f,c,.277f,.064f,Grey,Tar);
            Drum(a,.8f,c,.146f,.056f,Rust,Iron);
        }

        void Table(int side,float c)
        {
            float a=side*(x-1.071f);
            Obstacle(a,c,1.048f,.859f,1.032f,"Rusthaven | table");
            Drum(a,.103f,c,.352f,.119f,Iron,Tar);
            Drum(a,.441f,c,.087f,.718f,Grey,Iron);
            Drum(a,.808f,c,.556f,.104f,Iron,Grey,false,14);
            Drum(a,.866f,c,.5f,.018f,Iron,Iron,false,14);
            for(int sign=-1;sign<=1;sign+=2)
            {
                float seat=c+sign*.854f;
                Drum(a,.279f,seat,.092f,.459f,Tar,Grey,false,8);
                Drum(a,.512f,seat,.27f,.104f,Oxide,Wine);
                Box(a,.727f,seat+sign*.248f,.443f,.432f,.072f,Oxide);
                Box(a,.884f,seat+sign*.248f,.49f,.168f,.102f,Wine);
                Drum(a,.898f,c+sign*.298f,.149f,.033f,Grey,Linen);
            }
            Drum(a+.226f,.975f,c,.057f,.193f,Petrol,Tar,false,8);
        }

        void Ruin(float a,float c)
        {
            for(int side=-1;side<=1;side+=2)
            {
                float px=side*a,pz=side*c;
                Obstacle(px,pz,1.04f,.74f,1.764f,"Rusthaven | rubble");
                Patch(px,.05f,pz,1.21f,2.38f,Tar);
                for(int i=0;i<22;i++)
                {
                    float t=i*1.958f+serial;
                    float h=.16f+Abs(Cos(t))*.387f;
                    Box(px+Sin(t)*.32f,h*.5f+.045f,pz+Cos(t*1.12f)*.838f,.363f,
                        h,.324f,i%3==0?Oxide:i%3==1?Iron:Grey,t*45);
                }
                Beam(V(px+side*.31f,.281f,pz-side*1.316f),V(px-side*.523f,1.18f,pz+side*.792f),.124f,Oxide);
                Beam(V(px+side*.31f,.31f,pz+side*1.071f),V(px-side*.493f,1.316f,pz-side*.776f),.113f,Iron);
                for(int j=0;j<10;j++)
                    Patch(px+.39f*Sin(j),.052f+j*.001f,-pz+Cos(j*1.294f),.28f,.12f,j%2==0?Grey:Oxide,j*45);
            }
            Locker(1,c);
            Tyres(a,-c);
        }

        void Bike(float a,float c)
        {
            Obstacle(a,c,.724f,1.062f,2.168f,"Rusthaven | scrambler");
            Patch(a,.052f,c,.85f,2.433f,Tar);
            for(int sign=-1;sign<=1;sign+=2)
            {
                float hub=c+.779f*sign;
                Drum(a,.409f,hub,.363f,.214f,Tar,Iron,true,14);
                Drum(a,.409f,hub,.218f,.227f,Iron,Grey,true);
                Drum(a,.409f,hub,.097f,.274f,Oxide,Brass,true);
                float fork=a+sign*.145f;
                Beam(V(fork,.394f,c-.779f),V(fork,.449f,c+.228f),.084f,Iron);
                Beam(V(fork,.396f,c+.779f),V(fork,1.255f,c+.445f),.065f,Grey);
                Beam(V(fork,.389f,c-.779f),V(fork,.806f,c-.26f),.061f,Rust);
                Box(a+.352f*sign,1.288f,c+.421f,.218f,.072f,.095f,Tar);
                Box(a+.243f*sign,.804f,c-.619f,.237f,.338f,.449f,Board);
                Box(a+.243f*sign,.852f,c-.619f,.249f,.357f,.059f,Iron);
            }
            Drum(a,.557f,c,.226f,.463f,Iron,Oxide,true);
            for(int i=0;i<4;i++)Box(a,.614f+i*.054f,c+.106f,.414f,.028f,.291f,Grey);
            Box(a,.845f,c,.359f,.1f,1.263f,Rust);
            Box(a,.942f,c-.385f,.361f,.13f,.784f,Tar);
            Box(a,.989f,c+.214f,.426f,.251f,.519f,Wine);
            Drum(a,1.118f,c+.193f,.061f,.037f,Iron,Grey);
            Box(a,1.289f,c+.421f,.76f,.059f,.061f,Iron);
            Box(a,1.113f,c+.564f,.308f,.224f,.205f,Iron);
            Box(a,1.116f,c+.674f,.262f,.145f,.052f,Lamp);
            Box(a,.932f,c-.792f,.224f,.076f,.059f,Amber);
            Beam(V(a+.096f,.51f,c-.12f),V(a+.433f,.05f,c-.219f),.043f,Iron);
        }

        void Wash(int side)
        {
            float a=side*(x-.928f),pipe=side*(x-.4f);
            int n=Clamp(FloorToInt((2*z-.95f)/1.51f),2,4);
            float span=(2*z-1.11f)/n;
            for(int i=0;i<n;i++)
            {
                float pz=(i-(n-1)*.5f)*span;
                Patch(a,.051f,pz,1.159f,span-.146f,Grey);
                Patch(a,.054f,pz,1.042f,span-.215f,paint);
                Patch(a,.057f,pz,.314f,.314f,Tar);
                for(int j=-1;j<=1;j++)Patch(a,.06f,pz+j*.069f,.271f,.025f,Grey);
                Box(pipe,1.079f,pz,.047f,1.986f,.049f,Brass);
                Box(pipe,1.113f,pz,.103f,.137f,.426f,Grey);
                for(int j=-1;j<=1;j+=2)
                    Drum(pipe-side*.079f,1.113f,pz+j*.127f,.049f,.077f,Iron,j<0?Wine:Petrol,true,8);
                Box((pipe+a)*.5f,2.054f,pz,Abs(pipe-a),.045f,.055f,Brass);
                Drum(a,2.015f,pz,.154f,.091f,Iron,Grey);
                if(i==0)continue;
                float panel=pz-.5f*span;
                Obstacle(a,panel,1.123f,1.746f,.082f,"Rusthaven | partition");
                Box(a,.971f,panel,1.123f,1.557f,.084f,Petrol);
                Box(a,1.76f,panel,1.132f,.075f,.096f,Linen);
                Box(a-side*.534f,.89f,panel,.069f,1.762f,.11f,Iron);
            }
        }
    }
}
}
