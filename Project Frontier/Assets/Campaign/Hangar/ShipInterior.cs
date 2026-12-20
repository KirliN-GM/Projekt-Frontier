namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Rooms are built in local space. The floor, fittings and all solid surfaces share
// one draw; everything above the cutaway is a second, non-shadowing draw.
[DisallowMultipleComponent, DefaultExecutionOrder(90)]
public sealed class ShipInterior : MonoBehaviour
{
    Mesh shellMesh, canopyMesh, guideMesh;
    MeshRenderer canopy, guide;
    HangarCamera view;
    float halfWidth, halfDepth;
    const float Throat = 2.5f, Headroom = 4.2f, Link = 6f;

    public void Build(int room)
    {
        if (shellMesh) return;
        if (room < 2 || room > 5) throw new System.ArgumentOutOfRangeException(nameof(room));

        GameObject hall = GameObject.Find("Bulkheads");
        if (!hall || !hall.TryGetComponent(out MeshRenderer walls) || !walls.sharedMaterial)
            throw new System.InvalidOperationException("ShipInterior requires the hangar Bulkheads material.");

        var model = new Layout(room);
        model.Create();
        halfWidth = model.x;
        halfDepth = model.z;
        shellMesh = model.lower.Bake("Deck and equipment");
        canopyMesh = model.upper.Bake("Upper walls and ceiling");
        var marker = new Geometry();
        marker.Ring(0, 0, 0, .73f, .046f, Mint, 44);
        guideMesh = marker.Bake("Scout marker");

        MakeRenderer(shellMesh, walls.sharedMaterial, true);
        canopy = MakeRenderer(canopyMesh, walls.sharedMaterial, false);
        guide = MakeRenderer(guideMesh, walls.sharedMaterial, false);
        var deck = new GameObject("Deck collision") { layer = LayerMask.NameToLayer("Ground") };
        deck.transform.SetParent(transform, false);
        BoxCollider floor = deck.AddComponent<BoxCollider>();
        floor.center = new Vector3(0, -.15f, 0);
        floor.size = new Vector3(model.x * 2, .3f, model.z * 2);
        BoxCollider linkFloor = deck.AddComponent<BoxCollider>();
        linkFloor.center = new Vector3(0, -.15f, -model.z - Link/2);
        linkFloor.size = new Vector3(Throat*2, .3f, Link);

        var solids = new GameObject("Bulkheads and equipment") { layer = LayerMask.NameToLayer("ArenaObstacle") };
        solids.transform.SetParent(transform, false);
        foreach (var b in model.collision)
        {
            BoxCollider obstacle = solids.AddComponent<BoxCollider>();
            obstacle.center = b.center;
            obstacle.size = b.size;
        }
        EarlyRoute.Fit(transform,room);
        LateUpdate();
    }

    MeshRenderer MakeRenderer(Mesh mesh, Material shared, bool shadow)
    {
        GameObject part = new GameObject(mesh.name, typeof(MeshFilter), typeof(MeshRenderer));
        part.transform.SetParent(transform, false);
        part.GetComponent<MeshFilter>().sharedMesh = mesh;
        MeshRenderer r = part.GetComponent<MeshRenderer>();
        r.sharedMaterial = shared;
        r.lightProbeUsage = LightProbeUsage.Off;
        r.reflectionProbeUsage = ReflectionProbeUsage.Off;
        r.shadowCastingMode = shadow ? ShadowCastingMode.On : ShadowCastingMode.Off;
        return r;
    }

    void LateUpdate()
    {
        if (!canopy) return;
        if (!view)
        {
            var lens = Camera.main;
            if (lens) view = lens.GetComponent<HangarCamera>();
        }
        bool cutaway = !view || view.Mode == HangarCamera.View.Overhead;
        if (canopy.enabled == cutaway) canopy.enabled = !cutaway;
        bool mark = cutaway && view && view.player && view.player.gameObject.activeInHierarchy;
        if (mark)
        {
            var local = transform.InverseTransformPoint(view.player.position);
            mark = local.z < halfDepth && local.z >= -halfDepth-Link &&
                Mathf.Abs(local.x) <= (local.z >= -halfDepth ? halfWidth : Throat);
            local.y = .045f+CommandBridge.Surface(view.player.position);
            if (mark) guide.transform.localPosition = local;
        }
        if (guide.enabled != mark) guide.enabled = mark;
    }

    void OnDestroy()
    {
        if (shellMesh) Destroy(shellMesh);
        if (canopyMesh) Destroy(canopyMesh);
        if (guideMesh) Destroy(guideMesh);
    }

    // The alpha channel selects solid, self-lit or panoramic surfaces in Hardware.shader.
    static readonly Color32 Steel = new Color32(161,187,209,255);
    static readonly Color32 White = new Color32(234,238,238,255);
    static readonly Color32 Dark = new Color32(56,73,102,255);
    static readonly Color32 Iron = new Color32(100,127,161,255);
    static readonly Color32 Brass = new Color32(232,137,42,255);
    static readonly Color32 Wine = new Color32(148,29,53,255);
    static readonly Color32 Ember = new Color32(231,19,4,150);
    static readonly Color32 Gold = new Color32(255,97,8,150);
    static readonly Color32 Mint = new Color32(6,231,173,150);
    static readonly Color32 Blue = new Color32(11,104,235,150);
    static readonly Color32 Ice = new Color32(119,204,255,150);
    static readonly Color32 Dim = new Color32(4,27,51,150);
    enum Surface { Metal, Hatch, Paint, Vent, Window }

    sealed class Layout
    {
        internal readonly Geometry lower = new Geometry();
        internal readonly Geometry upper = new Geometry();
        internal readonly List<Bounds> collision = new List<Bounds>();
        internal readonly float x, z;
        readonly float top;
        readonly int room;
        readonly Color32 signal;

        public Layout(int number)
        {
            room = number;
            x = room == 2 ? 11 : room == 3 ? 12 : room == 4 ? 14 : 21;
            z = room == 2 ? 18 : room == 3 ? 20 : room == 4 ? 22 : 31;
            top = room == 5 ? 13 : room == 4 ? 10 : room == 2 ? 8 : 6.5f;
            signal = room == 2 ? Gold : room == 3 ? Mint : room == 4 ? Blue : Ice;
        }

        void Solid(float px, float pz, float width, float height, float length) =>
            collision.Add(new Bounds(new Vector3(px,height*.5f,pz),new Vector3(width,height,length)));

        public void Create()
        {
            Floor();
            Shell();
            EntryLink();
            switch (room)
            {
                case 2: SortingBay(); break;
                case 3: Lab(); break;
                case 4: Reactor(); break;
                case 5: Bridge(); break;
            }
        }

        void Floor()
        {
            // Alternating tiles, inset channels, runway ticks and chevrons. Flat faces
            // keep the entire deck traversable without adding per-tile colliders.
            int columns = Mathf.CeilToInt(x / 2);
            int rows = Mathf.CeilToInt(z / 2);
            float w = 2*x/columns, d = 2*z/rows;
            for (int i = 0; i < columns; i++)
            for (int j = 0; j < rows; j++)
            {
                float px = -x+w*(i+.5f), pz = -z+d*(j+.5f);
                bool lateral = Mathf.Abs(px) > x-4.1f;
                Color32 shade = lateral ? Iron : (i+j)%2==0 ? White : Steel;
                lower.Tile(px,0,pz,w,d,shade, lateral ? Surface.Vent : Surface.Metal);
                lower.Tile(px,.004f,pz-d*.5f,w,.042f,Dark);
                lower.Tile(px-w*.5f,.004f,pz,.042f,d,Dark);
            }
            for (int s=-1; s<=1; s+=2)
            {
                float lane = room == 5 ? 16.8f : 3.56f;
                lower.Tile(lane*s,.009f,0,.26f,2*z,Dark);
                lower.Tile((lane+.21f)*s,.01f,0,.08f,2*z,Brass);
                for (float j=-z+2;j<z;j+=3)
                    lower.Tile(lane*s,.017f,j,.085f,1.35f,signal);
                for (int j=0; j<3; j++)
                {
                    lower.Tile(.42f*s,.015f,-z+2+j*.45f,.97f,.15f,signal,Surface.Metal,s*27);
                    lower.Tile(.42f*s,.015f,z-5+j*.45f,.97f,.15f,signal,Surface.Metal,s*27);
                }
            }
        }

        void EntryLink()
        {
            float mid = -z-Link*.5f;
            // Inside surface of each wall is outside the 5 m clear lane.
            for(int s=-1;s<=1;s+=2)
            {
                Solid(s*(Throat+.25f),mid,.5f,Headroom,Link);
                lower.Box(s*(Throat+.29f),1.425f,mid,.34f,2.85f,Link,Steel,Surface.Hatch);
                upper.Box(s*(Throat+.29f),(2.85f+Headroom)*.5f,mid,.34f,Headroom-2.85f,Link,Iron,Surface.Vent);
                lower.Box(s*(Throat+.06f),.48f,mid,.12f,.09f,Link,signal);
                upper.Box(s*(Throat+.06f),3.18f,mid,.12f,.09f,Link,Ice);
                lower.Tile(s*1.72f,.016f,mid,.08f,Link,signal);
                // Deck stencils flank the arrow lane, including the bridge entrance.
                float laneX = s*1.19f;
                lower.Tile(laneX,.019f,mid,.86f,1.83f,Dark,Surface.Paint);
                int bits = room==2 ? 91 : room==3 ? 79 : room==4 ? 102 : 109;
                for(int seg=0;seg<7;seg++)
                {
                    if((bits&(1<<seg))==0) continue;
                    bool bar=seg==0||seg==3||seg==6;
                    float dx=bar?0:seg<3?.264f:-.264f;
                    float dz=seg==6?0:seg==0?.66f:seg==3?-.66f:seg==1||seg==5?.33f:-.33f;
                    lower.Tile(laneX+dx,.026f,mid+dz,bar?.59f:.1f,bar?.1f:.58f,signal,Surface.Paint);
                }
            }
            collision.Add(new Bounds(new Vector3(0,Headroom+.16f,mid),new Vector3(2*Throat,.32f,Link)));
            for(int i=0;i<3;i++)
            {
                float pz = mid+(i-1)*2;
                lower.Tile(0,0,pz,2*Throat+.32f,2,Steel,Surface.Vent);
                upper.Box(0,Headroom+.31f,pz,2*Throat+.34f,.28f,2,Iron,Surface.Hatch);
                upper.Box(0,Headroom+.09f,pz,2*Throat+.34f,.18f,.39f,Dark);
                upper.Box(0,Headroom+.055f,pz+.28f,2.65f,.11f,.14f,Ice);
                for(int s=-1;s<=1;s+=2)
                {
                    lower.Tile(s*.33f,.022f,pz,.74f,.09f,signal,Surface.Metal,s*27);
                    lower.Box(s*(Throat+.07f),1.425f,pz,.14f,2.85f,.24f,Iron);
                    upper.Box(s*(Throat+.07f),(2.85f+Headroom)*.5f,pz,.14f,Headroom-2.85f,.24f,Iron);
                }
            }
        }

        void Shell()
        {
            const float cut = 2.85f;
            int bays = Mathf.CeilToInt(z/3.2f);
            float d = z*2/bays;
            for (int s=-1; s<=1; s+=2)
            {
                Solid((x+.4f)*s,0,.8f,top,z*2+1);
                for (int i=0; i<bays; i++)
                {
                    float pz=-z+(i+.5f)*d;
                    lower.Box(s*(x+.48f),cut*.5f,pz,.5f,cut,d,room==3?White:Steel,
                        room==3?Surface.Paint:Surface.Hatch);
                    lower.Box(s*(x+.18f),.27f,pz,.3f,.54f,d,Dark);
                    lower.Box(s*(x+.12f),.45f,pz,.22f,.056f,d*.68f,signal);
                    lower.Box(s*(x+.13f),cut*.5f,pz-d*.5f,.26f,cut,.36f,Iron);
                    upper.Box(s*(x+.48f),(top+cut)*.5f,pz,.5f,top-cut,d,Iron,Surface.Vent);
                    upper.Box(s*(x-.05f),(top+cut)*.5f,pz-d*.5f,.62f,top-cut,.58f,Steel);
                    upper.Box(s*(x-.23f),cut+.44f,pz,.6f,.68f,d,Dark);
                    upper.Box(s*(x-.56f),cut+.47f,pz,.08f,.095f,d*.63f,i%3==0?Gold:Ice);
                }
                upper.Box(s*(x*.53f),top-.38f,0,.73f,.68f,z*2,Iron);
                upper.Box(s*(x*.53f),top-.75f,0,.2f,.07f,z*2,signal);

                bool open = s<0 || room!=5;
                float gap = open ? Throat : 0;
                float wing = x-gap;
                int n=Mathf.CeilToInt(wing/5);
                float w=wing/n;
                for(int t=-1;t<=1;t+=2)
                {
                    Solid(t*(gap+wing*.5f),s*(z+.4f),wing,top,.8f);
                    lower.Box(t*(x+.22f),cut*.5f,s*(z+.22f),.5f,cut,.5f,Dark);
                    upper.Box(t*(x+.22f),(top+cut)*.5f,s*(z+.22f),.5f,top-cut,.5f,Dark);
                    for(int i=0;i<n;i++)
                    {
                        float px=t*(gap+w*(i+.5f));
                        lower.Box(px,cut*.5f,s*(z+.43f),w,cut,.52f,Steel,Surface.Hatch);
                        lower.Box(px,.37f,s*(z+.09f),w,.74f,.17f,Iron,Surface.Vent);
                        lower.Box(px,.55f,s*(z+.01f),w*.58f,.08f,.03f,signal);
                        if(open) upper.Box(px,(top+cut)*.5f,s*(z+.43f),w,top-cut,.52f,Iron,Surface.Vent);
                    }
                    lower.Box((Throat+.09f)*t,cut*.5f,s*(z+.04f),.14f,cut,.12f,s<0?Gold:signal);
                    if(open) upper.Box((Throat+.09f)*t,(cut+Headroom)*.5f,s*(z+.04f),.14f,Headroom-cut,.12f,signal);
                }
                if(open)
                {
                    float peak=(top+Headroom)*.5f;
                    collision.Add(new Bounds(new Vector3(0,peak,s*(z+.4f)),new Vector3(Throat*2,top-Headroom,.8f)));
                    upper.Box(0,peak,s*(z+.43f),Throat*2,top-Headroom,.52f,Iron,Surface.Vent);
                    upper.Box(0,Headroom+.3f,s*(z-.15f),5.78f,.6f,.38f,Dark);
                    upper.Box(0,Headroom+.26f,s*(z-.35f),4.3f,.11f,.05f,s<0?Gold:signal);
                }
                else
                {
                    lower.Box(0,1.44f,s*(z+.12f),5.18f,2.88f,.21f,White,Surface.Hatch);
                    upper.Box(0,3.15f,s*(z-.15f),5.78f,.6f,.38f,Dark);
                    upper.Box(0,3.11f,s*(z-.35f),4.3f,.11f,.05f,signal);
                }
            }
            // High vaulted rib structure with one light well per bay.
            for (int i=0; i<bays; i++)
            {
                float pz=-z+(i+.5f)*d;
                for (int j=-2;j<2;j++)
                    upper.Box((j+.5f)*x*.5f,top+.15f,pz,x*.5f+.01f,.31f,d+.01f,Dark,Surface.Hatch);
                upper.Box(0,top-.52f,pz,2*x,1.06f,.46f,Iron);
                upper.Box(0,top-1.08f,pz,x*.43f,.08f,.32f,Ice);
                for(int s=-1;s<=1;s+=2)
                    upper.Beam(new Vector3(s*(x-.2f),top-3.1f,pz),
                        new Vector3(s*(x-3.3f),top-.51f,pz),.63f,.73f,Steel);
            }
        }

        void SortingBay()
        {
            // Alternating transfer pallets. A clear path runs behind either line.
            for (int s=-1;s<=1;s+=2)
            {
                float px=6.55f*s;
                for (int j=-1;j<=1;j++)
                {
                    float pz=j*10.1f+s*.92f;
                    int tiers = j==s ? 2 : 1;
                    float h=tiers*1.94f+.32f;
                    Solid(px,pz,3.54f,h,5.24f);
                    lower.Box(px,.16f,pz,3.54f,.32f,5.24f,Iron,Surface.Vent);
                    for (int k=0;k<tiers;k++)
                    {
                        float y=1.29f+1.94f*k;
                        Color32 finish=(j+k+s+3)%3==0 ? White : k==1?Steel:Brass;
                        lower.Box(px,y,pz,3.23f,1.89f,4.87f,finish,Surface.Paint);
                        for (int t=-1;t<=1;t+=2)
                        {
                            lower.Box(px,y+t*.89f,pz,3.4f,.13f,5,Iron);
                            lower.Box(px,y,pz+t*2.452f,2.52f,1.62f,.1f,Steel,Surface.Hatch);
                            lower.Box(px,y+.58f,pz+t*2.51f,.82f,.066f,.05f,Gold);
                            for(int l=-1;l<=1;l++)
                                lower.Box(px+t*1.635f,y,pz+l*2.22f,.13f,1.93f,.18f,Dark);
                        }
                    }
                    lower.Tile(px,h+.01f,pz,1.55f,.13f,Gold);
                    for(int t=-1;t<=1;t+=2)
                        lower.Tile(px+t*.88f,h+.01f,pz,.085f,4.83f,Dark);
                }
                upper.Box(px,top-1,0,.52f,.52f,2*z,Brass);
                upper.Box(px,top-1.28f,0,.8f,.14f,2*z,Steel);
                for (int j=-1;j<=1;j+=2)
                    upper.Box(px+j*1.3f,top-1.94f,0,.22f,1.63f,1.27f,Brass);
                upper.Box(px,top-2.67f,0,3.45f,.34f,1.58f,Iron,Surface.Vent);
                upper.Box(px,top-2.87f,0,2.8f,.09f,.42f,Gold);
            }
        }

        void Lab()
        {
            for(int s=-1;s<=1;s+=2)
            {
                // Containment chambers. Each opaque inner sleeve has its own
                // emissive ribs so no transparent sorting passes are needed.
                for (int j=-1; j<=1; j++)
                {
                    float px=s*7.35f, pz=j*11+s*1.45f;
                    if(j==-s) { Console(px,pz,s,Ice); continue; }
                    bool infected=j==0;
                    Color32 tint=infected ? Ember : Mint;
                    Solid(px,pz,3.1f,4.12f,3.1f);
                    lower.Box(px,.23f,pz,3.1f,.46f,3.1f,Steel,Surface.Hatch);
                    lower.Drum(px,2,pz,1.16f,3,infected?Wine:Steel,Surface.Vent);
                    for (int t=0;t<12;t++)
                    {
                        float a=t*Mathf.PI/6;
                        float dx=Mathf.Sin(a), dz=Mathf.Cos(a);
                        lower.Box(px+dx*1.19f,2,pz+dz*1.19f,.095f,2.74f,.095f,t%3==0?White:tint);
                    }
                    for (int k=0;k<2;k++)
                    {
                        lower.Drum(px,.62f+k*2.96f,pz,1.46f,.47f,White,Surface.Paint);
                        lower.Drum(px,.69f+k*2.76f,pz,1.48f,.075f,tint);
                    }
                    lower.Drum(px,3.95f,pz,1.02f,.33f,Dark,Surface.Hatch);
                    lower.Ring(px,4.13f,pz,.76f,.095f,tint,24);
                    if (infected)
                    {
                        // Twisted mineral tendrils are integral to the tower mesh.
                        for (int t=0;t<4;t++)
                        {
                            Vector3 last=default;
                            for (int i=0;i<11;i++)
                            {
                                float a=t*1.56f+i*.29f+.27f*Mathf.Sin(i+t);
                                Vector3 p=new Vector3(px+1.31f*Mathf.Sin(a),.78f+i*.281f,pz+1.31f*Mathf.Cos(a));
                                if(i!=0) lower.Beam(last,p,.22f,.23f,i==t+4?Ember:Wine);
                                last=p;
                            }
                        }
                        upper.Beam(new Vector3(px,3.97f,pz),new Vector3(px+s*1.75f,top,pz+.45f),.42f,.45f,Wine);
                    }
                }
            }
        }

        void Reactor()
        {
            // Both staircases use a continuous collision ramp, with the
            // visible tread faces centred on it to keep the FPS view steady.
            const float rise=EarlyRoute.Rise;
            for(int j=-7;j<7;j++){
                float x0=2*j+1;
                lower.Box(x0,rise*.5f,0,1.998f,rise,12,(j&1)==0?Steel:Iron,Surface.Vent);
                for(int k=-2;k<=2;k++)
                    lower.Tile(x0,rise+.012f,k*2.35f,1.96f,2.29f,(j+k)%2==0?Steel:White,Surface.Metal);
            }
            for(int s=-1;s<=1;s+=2){
                for(int j=0;j<12;j++){
                    float h=rise*(j+.5f)/12, z0=s*(11-(j+.5f)*5/12);
                    lower.Box(0,h*.5f,z0,28,h,5f/12,Steel,Surface.Vent);
                    lower.Tile(0,h+.006f,z0+s*.17f,28,.067f,(j==0||j==11)?Gold:Dark);
                    for(int i=-1;i<=1;i++)
                        lower.Tile(11.9f*i,h+.01f,z0+s*.17f,1.47f,.064f,Blue);
                }
                for(int j=-1;j<=1;j++){
                    lower.Tile(s*12.18f,rise+.028f,j*3.6f,.16f,2.9f,Blue);
                    for(int k=-1;k<=1;k+=2)
                        lower.Tile(s*(12.18f+k*.31f),rise+.03f,j*3.6f+.81f,.81f,.13f,Gold,Surface.Metal,26*s*k);
                }
            }
            // Split cores frame the through route. Coil stacks and three separate
            // bus bars above the lane leave the camera free below the cutaway.
            for(int s=-1;s<=1;s+=2)
            {
                float px=s*8.15f;
                Solid(px,0,5.68f,top,5.68f);
                lower.Box(px,.3f,0,5.68f,.6f,5.68f,Steel,Surface.Hatch);
                lower.Drum(px,1.78f,0,2.46f,2.55f,Dark,Surface.Vent);
                upper.Drum(px,6.45f,0,2.3f,7,Iron,Surface.Vent);
                for(int j=0;j<12;j++)
                {
                    float y=.87f+j*.745f;
                    Geometry g=j<4 ? lower : upper;
                    g.Drum(px,y,0,2.58f,.33f,Steel,Surface.Hatch);
                    g.Drum(px,y+.25f,0,2.53f,.13f,j%4==0 ? Ice : Blue);
                }
                for(int j=0;j<8;j++)
                {
                    float a=(j+.5f)*Mathf.PI*.25f;
                    float dx=px+2.67f*Mathf.Sin(a),dz=2.67f*Mathf.Cos(a);
                    lower.Box(dx,1.98f,dz,.37f,2.82f,.37f,Brass);
                    upper.Box(dx,6.64f,dz,.37f,6.57f,.37f,Brass);
                }
                lower.Ring(px,.023f,0,4.12f,.09f,Blue,48);
                lower.Ring(px,.024f,0,4.29f,.07f,Brass,48);
                for(int k=-1;k<=1;k+=2)
                {
                    float pz=k*13.4f;
                    Console(px,pz,s,Gold);
                    lower.Tile(px,.013f,k*6.37f,1.1f,6.25f,Dark,Surface.Vent);
                    lower.Tile(px,.019f,k*6.37f,.09f,6.25f,Blue);
                }
            }
            for(int i=-1;i<=1;i++)
            {
                upper.Box(0,7.23f,i*1.1f,12,.73f,.71f,Dark);
                upper.Box(0,6.84f,i*1.1f,10,.08f,.23f,i==0?Ice:Blue);
            }
        }

        void Bridge()
        {
            // The observation panel reuses exactly the artwork strip used by
            // the dock glass mask, spanning the bow without a seam in the planet.
            upper.Pane(0,(top+2.85f)*.5f,z+.08f,2*x,top-2.85f);
            lower.Ring(0,.026f,0,9.3f,.095f,Gold,80);
            lower.Ring(0,.022f,0,9.62f,.31f,Brass,80);
            lower.Ring(0,.025f,0,10.03f,.06f,Ice,80);
            lower.Ring(0,.023f,0,3.82f,.18f,Iron,48);
            lower.Ring(0,.026f,0,3.48f,.066f,Gold,48);
            for (int i=0;i<48;i++)
            {
                float angle=i*7.5f;
                float px=Mathf.Sin(angle*Mathf.Deg2Rad)*8.85f;
                float pz=Mathf.Cos(angle*Mathf.Deg2Rad)*8.85f;
                lower.Tile(px,.025f,pz,.075f,i%4==0?.58f:.28f,i%4==0?Ice:Gold,Surface.Metal,angle);
            }
            for (int s=-1;s<=1;s+=2)
            {
                for (int j=-1;j<=1;j+=2) Console(s*12.7f,j*10.7f,s,j<0?Gold:Ice);
                for (int j=0;j<3;j++)
                {
                    float px=s*(6.8f+j*4.82f);
                    Console(px,z-5.7f,s,j==0?Gold:Ice);
                }
                // Inclined spars frame the far panoramic view.
                for(int k=0;k<4;k++)
                {
                    float pz=13.7f+k*4.3f;
                    upper.Beam(new Vector3(s*(x-.2f),3.7f,pz),
                        new Vector3(s*(x-6.1f),top-.8f,pz),.83f,1.08f,Steel);
                    upper.Beam(new Vector3(s*(x-.8f),3.7f,pz),
                        new Vector3(s*(x-6.7f),top-.8f,pz),.075f,.81f,Gold);
                }
            }
        }

        void Console(float px,float pz,int side,Color32 lamp)
        {
            Solid(px,pz,3.7f,1.72f,2.2f);
            lower.Box(px,.28f,pz,3.6f,.56f,2.16f,Iron,Surface.Hatch);
            lower.Box(px,.88f,pz,3.21f,.8f,1.81f,Steel,Surface.Vent);
            lower.Box(px,1.19f,pz,3.7f,.17f,2.2f,Dark);
            lower.Box(px,1.46f,pz+.46f,3.47f,.49f,.65f,Steel,Surface.Hatch);
            lower.Box(px,1.47f,pz+.12f,3.23f,.41f,.035f,Dim);
            lower.Tile(px,1.29f,pz-.48f,3.14f,.8f,Dim);
            lower.Tile(px,1.72f,pz+.46f,2.9f,.06f,lamp);
            for (int j=0;j<13;j++)
            {
                float width = .075f + .185f*(.5f+.5f*Mathf.Sin(j*1.7f+side));
                lower.Box(px+(j-6)*.225f,1.312f+width*.5f,pz+.094f,.13f,width,.024f,lamp);
                lower.Tile(px+(j-6)*.225f,1.30f,pz-.47f,.12f,width*1.9f,j%3==0?Ice:lamp);
            }
        }
    }

    sealed class Geometry
    {
        readonly List<Vector3> pos = new List<Vector3>(12288);
        readonly List<Vector3> normals = new List<Vector3>(12288);
        readonly List<Vector2> uv = new List<Vector2>(12288);
        readonly List<Color32> colors = new List<Color32>(12288);
        readonly List<int> indices = new List<int>(18432);

        public Mesh Bake(string name)
        {
            var mesh = new Mesh { name=name };
            mesh.SetVertices(pos);
            mesh.SetNormals(normals);
            mesh.SetColors(colors);
            mesh.SetUVs(0,uv);
            mesh.SetTriangles(indices,0);
            mesh.UploadMeshData(true);
            return mesh;
        }

        public void Pane(float x,float y,float z,float w,float h) =>
            Face(new Vector3(x,y,z), Vector3.left*(w*.5f), Vector3.up*(h*.5f),
                new Color32(255,255,255,0),Surface.Window);

        public void Tile(float x,float y,float z,float w,float d,Color32 tint,Surface tex=Surface.Metal,float angle=0)
        {
            var r=Quaternion.AngleAxis(angle,Vector3.up);
            Face(new Vector3(x,y,z),r*Vector3.right*(w*.5f),r*Vector3.back*(d*.5f),tint,tex);
        }

        public void Ring(float x,float y,float z,float radius,float width,Color32 tint,int count)
        {
            float angle=360f/count;
            float length=2*(radius+width*.5f)*Mathf.Tan(angle*.5f*Mathf.Deg2Rad);
            for (int i=0;i<count;i++)
            {
                float a=i*angle;
                Tile(x+Mathf.Sin(a*Mathf.Deg2Rad)*radius,y,z+Mathf.Cos(a*Mathf.Deg2Rad)*radius,length,width,tint,Surface.Metal,a);
            }
        }

        public void Drum(float x,float y,float z,float radius,float height,Color32 tint,Surface tex=Surface.Metal)
        {
            const int count=16;
            Vector3 p = new Vector3(x,y,z);
            Vector3 h = Vector3.up*(height*.5f);
            for(int i=0;i<count;i++)
            {
                float a=i*2*Mathf.PI/count;
                float b=(i+1)*2*Mathf.PI/count;
                var u=radius*new Vector3(Mathf.Sin(a),0,Mathf.Cos(a));
                var v=radius*new Vector3(Mathf.Sin(b),0,Mathf.Cos(b));
                Face(p+(u+v)*.5f,(v-u)*.5f,h,tint,tex);
                Cap(p+h,u,v,tint);
                Cap(p-h,v,u,tint);
            }
        }

        void Cap(Vector3 p,Vector3 a,Vector3 b,Color32 tint)
        {
            int k=pos.Count;
            pos.Add(p); pos.Add(p+a); pos.Add(p+b);
            Vector3 normal=Vector3.Cross(a,b).normalized;
            uv.Add(new Vector2(.25f,.25f));
            uv.Add(new Vector2(.25f+a.x*.08f,.25f+a.z*.08f));
            uv.Add(new Vector2(.25f+b.x*.08f,.25f+b.z*.08f));
            for(int j=0;j<3;j++)
            {
                normals.Add(normal); colors.Add(tint); indices.Add(k+j);
            }
        }

        public void Beam(Vector3 a,Vector3 b,float w,float h,Color32 tint)
        {
            Vector3 dir=(b-a).normalized;
            Vector3 u=Vector3.Cross(Mathf.Abs(dir.y)>.97f?Vector3.right:Vector3.up,dir).normalized;
            Prism((a+b)*.5f,u*(w*.5f),Vector3.Cross(dir,u)*(h*.5f),(b-a)*.5f,tint,Surface.Metal);
        }

        public void Box(float x,float y,float z,float w,float h,float d,Color32 tint,Surface tex=Surface.Metal) =>
            Prism(new Vector3(x,y,z),Vector3.right*(w*.5f),Vector3.up*(h*.5f),Vector3.forward*(d*.5f),tint,tex);

        void Prism(Vector3 p,Vector3 a,Vector3 b,Vector3 c,Color32 tint,Surface tex)
        {
            Face(p+a,b,c,tint,tex); Face(p-a,c,b,tint,tex);
            Face(p+b,c,a,tint,tex); Face(p-b,a,c,tint,tex);
            Face(p+c,a,b,tint,tex); Face(p-c,b,a,tint,tex);
        }

        void Face(Vector3 center,Vector3 a,Vector3 b,Color32 tint,Surface tex)
        {
            int k=pos.Count;
            var n=Vector3.Cross(a,b).normalized;
            pos.Add(center-a-b); pos.Add(center+a-b); pos.Add(center+a+b); pos.Add(center-a+b);
            bool pane=tex==Surface.Window;
            float left=pane?0:tex==Surface.Vent||tex==Surface.Paint?.515f:.015f;
            float bottom=pane?.89f:tex==Surface.Hatch||tex==Surface.Paint?.515f:.015f;
            float right=pane?1:left+.47f, top=pane?1:bottom+.47f;
            uv.Add(new Vector2(left,bottom)); uv.Add(new Vector2(right,bottom));
            uv.Add(new Vector2(right,top)); uv.Add(new Vector2(left,top));
            for(int i=0; i<4; i++) { normals.Add(n); colors.Add(tint); }
            indices.Add(k); indices.Add(k+1); indices.Add(k+2);
            indices.Add(k); indices.Add(k+2); indices.Add(k+3);
        }
    }
}
}
